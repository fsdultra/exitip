#include "server.h"

#include "logger.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define BACKLOG 10
/* Worst case: 65535 ports of up to 5 digits separated by commas, plus '\n' and '\0'. */
#define MAX_LIST_RESPONSE ((size_t)65535 * 6 + 2)

static int create_server_socket(int port) {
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
    addr.sin_addr.s_addr = INADDR_ANY;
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

static void build_list_response(char *buf, const int *ports, int total_ports) {
    size_t offset = 0;
    for (int i = 0; i < total_ports; i++) {
        int written = snprintf(buf + offset, MAX_LIST_RESPONSE - offset, "%s%d", i ? "," : "", ports[i]);
        offset += (size_t)written;
    }
    buf[offset] = '\n';
    buf[offset + 1] = '\0';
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
    char discard[4096];
    while (recv(client_fd, discard, sizeof(discard), 0) > 0) {
    }

    close(client_fd);
}

int server_run(const int *ports, int total_ports, int list_port) {
    static char list_response[MAX_LIST_RESPONSE];
    build_list_response(list_response, ports, total_ports);

    struct pollfd *sockets = calloc((size_t)total_ports + 1, sizeof(*sockets));
    if (sockets == NULL) {
        log_perror("calloc");
        return -1;
    }

    int count = 0;
    int list_index = -1;

    for (int i = 0; i < total_ports; i++) {
        sockets[count].fd = create_server_socket(ports[i]);
        if (sockets[count].fd < 0) {
            goto fail;
        }
        sockets[count].events = POLLIN;
        if (ports[i] == list_port) {
            list_index = count;
        }
        count++;
    }

    if (list_index == -1) {
        sockets[count].fd = create_server_socket(list_port);
        if (sockets[count].fd < 0) {
            goto fail;
        }
        sockets[count].events = POLLIN;
        list_index = count;
        count++;
    }

    log_server_start(ports, total_ports);

    int result_code = 0;
    while (1) {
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

            struct sockaddr_in local;
            socklen_t local_len = sizeof(local);
            getsockname(client_fd, (struct sockaddr *)&local, &local_len);

            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &client.sin_addr, ip, sizeof(ip));
            log_connection(ip, ntohs(client.sin_port), ntohs(local.sin_port));

            if (i == list_index) {
                send_all(client_fd, list_response, strlen(list_response));
            } else {
                char response[INET_ADDRSTRLEN + 2];
                int len = snprintf(response, sizeof(response), "%s\n", ip);
                send_all(client_fd, response, (size_t)len);
            }
            close_client(client_fd);
        }
    }

    for (int i = 0; i < count; i++) {
        close(sockets[i].fd);
    }
    free(sockets);
    return result_code;

fail:
    for (int i = 0; i < count; i++) {
        close(sockets[i].fd);
    }
    free(sockets);
    return -1;
}
