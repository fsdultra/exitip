#include "server.h"

#include "config.h"
#include "logger.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define BACKLOG 512
/* Max time to wait for a client request to distinguish HTTP from raw TCP. */
#define HTTP_DETECT_TIMEOUT_MS 100
/* Worst case: 65535 ports of 5 digits + comma, plus JSON wrapper and newline. */
#define MAX_LIST_RESPONSE ((size_t)65535 * 6 + 32)
#define MAX_RATE_ENTRIES 1024
#define RATE_WINDOW_SECONDS 60

#define PROTO_RAW 0
#define PROTO_HTTP 1
#define PROTO_HTTP_HEAD 2

typedef struct {
    uint32_t address;
    time_t window_start;
    unsigned int count;
    int used;
} rate_entry_t;

static volatile sig_atomic_t reload_requested;

static void handle_sighup(int signal_number) {
    (void)signal_number;
    reload_requested = 1;
}

static int create_server_socket(struct in_addr bind_addr, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        log_perror("socket");
        return -1;
    }

    int opt = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        log_perror("setsockopt");
        close(fd);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr = bind_addr;
    addr.sin_port = htons((uint16_t)port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        log_perror("bind");
        close(fd);
        return -1;
    }

    if (listen(fd, BACKLOG) < 0) {
        log_perror("listen");
        close(fd);
        return -1;
    }

    return fd;
}

static size_t build_list_response(char *buf, const int *ports, int total_ports, int json) {
    size_t offset = 0;

    if (json) {
        memcpy(buf, "{\"ports\":[", 10);
        offset = 10;
    }

    for (int i = 0; i < total_ports; i++) {
        int written = snprintf(buf + offset, MAX_LIST_RESPONSE - offset, "%s%d", i ? "," : "", ports[i]);
        offset += (size_t)written;
    }

    if (json) {
        memcpy(buf + offset, "]}\n", 3);
        offset += 3;
    } else {
        buf[offset++] = '\n';
    }
    buf[offset] = '\0';
    return offset;
}

static int detect_protocol(int client_fd) {
    struct pollfd pfd;
    pfd.fd = client_fd;
    pfd.events = POLLIN;
    pfd.revents = 0;

    int rc;
    do {
        rc = poll(&pfd, 1, HTTP_DETECT_TIMEOUT_MS);
    } while (rc < 0 && errno == EINTR);

    if (rc <= 0 || !(pfd.revents & POLLIN)) {
        return PROTO_RAW;
    }

    char peek[16];
    ssize_t n = recv(client_fd, peek, sizeof(peek), MSG_PEEK | MSG_DONTWAIT);
    if (n <= 0) {
        return PROTO_RAW;
    }

    static const char *head_method = "HEAD ";
    if ((size_t)n >= strlen(head_method) && memcmp(peek, head_method, strlen(head_method)) == 0) {
        return PROTO_HTTP_HEAD;
    }

    static const char *methods[] = {"GET ", "POST ", "PUT ", "DELETE ", "OPTIONS ", "PATCH ", NULL};
    for (int i = 0; methods[i] != NULL; i++) {
        size_t len = strlen(methods[i]);
        if ((size_t)n >= len && memcmp(peek, methods[i], len) == 0) {
            return PROTO_HTTP;
        }
    }

    return PROTO_RAW;
}

static void drain_pending(int fd) {
    char buf[4096];
    for (int i = 0; i < 16; i++) {
        ssize_t n = recv(fd, buf, sizeof(buf), MSG_DONTWAIT);
        if (n <= 0) {
            break;
        }
    }
}

static void send_all(int fd, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, buf + sent, len - sent, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            break;
        }
        sent += (size_t)n;
    }
}

static void close_client(int client_fd) {
    shutdown(client_fd, SHUT_WR);

    int flags = fcntl(client_fd, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(client_fd, F_SETFL, flags | O_NONBLOCK);
    }

    /* Drain pending client data so close() sends FIN instead of TCP RST. */
    drain_pending(client_fd);

    close(client_fd);
}

static int client_is_allowed(const struct in_addr *address, const acl_list_t *acl) {
    if (acl == NULL || acl->count == 0) {
        return 1;
    }

    uint32_t client = ntohl(address->s_addr);
    for (int i = 0; i < acl->count; i++) {
        if ((client & acl->items[i].mask) == acl->items[i].network) {
            return 1;
        }
    }
    return 0;
}

static int rate_limit_allows(uint32_t address, int limit, rate_entry_t *entries) {
    if (limit <= 0) {
        return 1;
    }

    time_t now = time(NULL);
    rate_entry_t *free_entry = NULL;
    rate_entry_t *oldest = &entries[0];

    for (int i = 0; i < MAX_RATE_ENTRIES; i++) {
        rate_entry_t *entry = &entries[i];
        if (!entry->used) {
            free_entry = entry;
            break;
        }
        if (entry->window_start < oldest->window_start) {
            oldest = entry;
        }
        if (entry->address == address) {
            if (now - entry->window_start >= RATE_WINDOW_SECONDS) {
                entry->window_start = now;
                entry->count = 0;
            }
            if (entry->count >= (unsigned int)limit) {
                return 0;
            }
            entry->count++;
            return 1;
        }
    }

    rate_entry_t *entry = free_entry != NULL ? free_entry : oldest;
    entry->used = 1;
    entry->address = address;
    entry->window_start = now;
    entry->count = 1;
    return 1;
}

static void handle_client(int client_fd, int is_list_port, const server_options_t *options,
                          const char *list_response, size_t list_response_len) {
    struct sockaddr_in client;
    socklen_t client_len = sizeof(client);
    if (getpeername(client_fd, (struct sockaddr *)&client, &client_len) < 0) {
        log_perror("getpeername");
        close(client_fd);
        return;
    }

    struct sockaddr_in local;
    socklen_t local_len = sizeof(local);
    memset(&local, 0, sizeof(local));
    getsockname(client_fd, (struct sockaddr *)&local, &local_len);

    char ip[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &client.sin_addr, ip, sizeof(ip)) == NULL) {
        snprintf(ip, sizeof(ip), "unknown");
    }

    int sport = ntohs(client.sin_port);
    int dport = ntohs(local.sin_port);
    if (!options->quiet) {
        log_connection(ip, sport, dport);
    }

    const char *body = list_response;
    size_t body_len = list_response_len;
    char body_buf[128];

    if (!is_list_port) {
        int len;
        if (options->json) {
            len = snprintf(body_buf, sizeof(body_buf),
                           "{\"ip\":\"%s\",\"sport\":%d,\"dport\":%d}\n", ip, sport, dport);
        } else if (options->source_port) {
            len = snprintf(body_buf, sizeof(body_buf), "%s:%d\n", ip, sport);
        } else {
            len = snprintf(body_buf, sizeof(body_buf), "%s\n", ip);
        }
        body = body_buf;
        body_len = (size_t)len;
    }

    int proto = detect_protocol(client_fd);
    if (proto != PROTO_RAW) {
        drain_pending(client_fd);
        const char *content_type = options->json ? "application/json" : "text/plain";
        char header[256];
        int hlen = snprintf(header, sizeof(header),
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: %s\r\n"
                            "Content-Length: %zu\r\n"
                            "Connection: close\r\n"
                            "\r\n",
                            content_type, body_len);
        send_all(client_fd, header, (size_t)hlen);
        if (proto == PROTO_HTTP) {
            send_all(client_fd, body, body_len);
        }
    } else {
        send_all(client_fd, body, body_len);
    }

    close_client(client_fd);
}

static int build_socket_set(struct in_addr bind_addr, const int *ports, int total_ports,
                            int list_port, struct pollfd *old_sockets, int old_count,
                            const int *old_socket_ports, struct pollfd **out_sockets,
                            int **out_socket_ports, int *out_count, int *out_list_index) {
    int capacity = total_ports + 1;
    struct pollfd *new_sockets = calloc((size_t)capacity, sizeof(*new_sockets));
    int *new_socket_ports = calloc((size_t)capacity, sizeof(*new_socket_ports));
    unsigned char *old_used = calloc((size_t)old_count, sizeof(*old_used));
    unsigned char *new_created = calloc((size_t)capacity, sizeof(*new_created));
    if (new_sockets == NULL || new_socket_ports == NULL || new_created == NULL ||
        (old_count > 0 && old_used == NULL)) {
        log_perror("calloc");
        free(new_sockets);
        free(new_socket_ports);
        free(old_used);
        free(new_created);
        return -1;
    }

    int count = 0;
    int list_index = -1;
    for (int pass = 0; pass < 2; pass++) {
        int desired_count = pass == 0 ? total_ports : 1;
        for (int item = 0; item < desired_count; item++) {
            int port = pass == 0 ? ports[item] : list_port;
            if (pass == 1 && list_index != -1) {
                break;
            }

            int old_index = -1;
            for (int i = 0; i < old_count; i++) {
                if (!old_used[i] && old_socket_ports[i] == port) {
                    old_index = i;
                    break;
                }
            }

            if (old_index >= 0) {
                new_sockets[count].fd = old_sockets[old_index].fd;
                old_used[old_index] = 1;
            } else {
                new_sockets[count].fd = create_server_socket(bind_addr, port);
                if (new_sockets[count].fd < 0) {
                    for (int i = 0; i < count; i++) {
                        if (new_created[i]) {
                            close(new_sockets[i].fd);
                        }
                    }
                    free(new_sockets);
                    free(new_socket_ports);
                    free(old_used);
                    free(new_created);
                    return -1;
                }
                new_created[count] = 1;
            }

            new_sockets[count].events = POLLIN;
            new_socket_ports[count] = port;
            if (port == list_port) {
                list_index = count;
            }
            count++;
        }
    }

    for (int i = 0; i < old_count; i++) {
        if (!old_used[i]) {
            close(old_sockets[i].fd);
        }
    }

    free(old_used);
    free(new_created);
    *out_sockets = new_sockets;
    *out_socket_ports = new_socket_ports;
    *out_count = count;
    *out_list_index = list_index;
    return 0;
}

int server_run(const server_options_t *options) {
    static char list_response[MAX_LIST_RESPONSE];
    port_list_t active_ports = {0};
    active_ports.count = options->total_ports;
    memcpy(active_ports.items, options->ports, (size_t)options->total_ports * sizeof(options->ports[0]));
    for (int i = 0; i < active_ports.count; i++) {
        active_ports.seen[active_ports.items[i]] = 1;
    }

    int active_list_port = options->list_port;
    int active_rate_limit = options->rate_limit;
    acl_list_t active_acl = options->acl != NULL ? *options->acl : (acl_list_t){0};
    server_options_t runtime_options = *options;
    runtime_options.ports = active_ports.items;
    runtime_options.acl = &active_acl;
    runtime_options.list_port = active_list_port;
    runtime_options.rate_limit = active_rate_limit;

    struct pollfd *sockets = NULL;
    int *socket_ports = NULL;
    int count = 0;
    int list_index = -1;
    if (build_socket_set(runtime_options.bind_addr, active_ports.items, active_ports.count,
                         active_list_port, NULL, 0, NULL, &sockets, &socket_ports,
                         &count, &list_index) != 0) {
        return -1;
    }

    size_t list_response_len = build_list_response(list_response, active_ports.items,
                                                    active_ports.count, options->json);
    rate_entry_t rate_entries[MAX_RATE_ENTRIES] = {0};
    struct sigaction action;
    struct sigaction old_action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = handle_sighup;
    sigemptyset(&action.sa_mask);
    sigaction(SIGHUP, &action, &old_action);

    log_server_start(active_ports.items, active_ports.count);

    int result_code = 0;
    while (1) {
        if (reload_requested) {
            reload_requested = 0;
            if (runtime_options.config_path == NULL) {
                fprintf(stderr, "SIGHUP ignored: no configuration file was provided\n");
            } else {
                port_list_t new_ports = {0};
                acl_list_t new_acl = {0};
                int new_list_port = -1;
                int new_rate_limit = 0;
                if (load_ports_from_config(runtime_options.config_path, &new_ports,
                                           &new_list_port, &new_rate_limit, &new_acl) != 0) {
                    fprintf(stderr, "SIGHUP reload failed; keeping the current configuration\n");
                } else if (new_list_port < 0) {
                    new_list_port = DEFAULT_LIST_PORT;
                    if (build_socket_set(runtime_options.bind_addr, new_ports.items,
                                         new_ports.count, new_list_port, sockets, count,
                                         socket_ports, &sockets, &socket_ports, &count,
                                         &list_index) != 0) {
                        fprintf(stderr, "SIGHUP reload failed while opening new ports; keeping the current configuration\n");
                    } else {
                        active_ports = new_ports;
                        active_list_port = new_list_port;
                        active_rate_limit = new_rate_limit;
                        active_acl = new_acl;
                        runtime_options.ports = active_ports.items;
                        runtime_options.total_ports = active_ports.count;
                        runtime_options.list_port = active_list_port;
                        runtime_options.rate_limit = active_rate_limit;
                        runtime_options.acl = &active_acl;
                        list_response_len = build_list_response(list_response, active_ports.items,
                                                                active_ports.count, options->json);
                        log_server_start(active_ports.items, active_ports.count);
                    }
                } else if (build_socket_set(runtime_options.bind_addr, new_ports.items,
                                            new_ports.count, new_list_port, sockets, count,
                                            socket_ports, &sockets, &socket_ports, &count,
                                            &list_index) != 0) {
                    fprintf(stderr, "SIGHUP reload failed while opening new ports; keeping the current configuration\n");
                } else {
                    active_ports = new_ports;
                    active_list_port = new_list_port;
                    active_rate_limit = new_rate_limit;
                    active_acl = new_acl;
                    runtime_options.ports = active_ports.items;
                    runtime_options.total_ports = active_ports.count;
                    runtime_options.list_port = active_list_port;
                    runtime_options.rate_limit = active_rate_limit;
                    runtime_options.acl = &active_acl;
                    list_response_len = build_list_response(list_response, active_ports.items,
                                                            active_ports.count, options->json);
                    log_server_start(active_ports.items, active_ports.count);
                }
            }
        }

        int result = poll(sockets, (nfds_t)count, -1);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            log_perror("poll");
            result_code = -1;
            break;
        }

        for (int i = 0; i < count; i++) {
            if (!(sockets[i].revents & POLLIN)) {
                continue;
            }

            struct sockaddr_in client;
            socklen_t client_len = sizeof(client);
            int client_fd = accept(sockets[i].fd, (struct sockaddr *)&client, &client_len);
            if (client_fd < 0) {
                log_perror("accept");
                continue;
            }

            if (!client_is_allowed(&client.sin_addr, runtime_options.acl) ||
                !rate_limit_allows(client.sin_addr.s_addr, runtime_options.rate_limit, rate_entries)) {
                close_client(client_fd);
                continue;
            }

            handle_client(client_fd, i == list_index, &runtime_options,
                          list_response, list_response_len);
        }
    }

    sigaction(SIGHUP, &old_action, NULL);
    for (int i = 0; i < count; i++) {
        close(sockets[i].fd);
    }
    free(sockets);
    free(socket_ports);
    return result_code;
}
