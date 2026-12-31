#include "server.h"

#include "logger.h"

#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define BACKLOG 10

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

static void handle_client(int client_fd, const struct sockaddr_in *client, int dest_port) {
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client->sin_addr, ip, sizeof(ip));
    int source_port = ntohs(client->sin_port);

    log_connection(ip, source_port, dest_port);

    char response[INET_ADDRSTRLEN + 2];
    snprintf(response, sizeof(response), "%s\n", ip);
    send(client_fd, response, strlen(response), MSG_NOSIGNAL);
}

static void handle_list_request(int client_fd, const struct sockaddr_in *client, int dest_port, const int *ports, int total_ports) {
    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client->sin_addr, ip, sizeof(ip));
    log_connection(ip, ntohs(client->sin_port), dest_port);

    char response[4096];
    size_t offset = 0;

    for (int i = 0; i < total_ports; i++) {
        int written = snprintf(response + offset, sizeof(response) - offset, "%s%d", i ? "," : "", ports[i]);
        if (written < 0) {
            return;
        }
        offset += (size_t)written;
        if (offset >= sizeof(response)) {
            offset = sizeof(response) - 1;
            break;
        }
    }

    if (offset < sizeof(response)) {
        response[offset++] = '\n';
    }

    send(client_fd, response, offset, MSG_NOSIGNAL);
}

int server_run(const int *ports, int total_ports, int list_port) {
    int max_sockets = total_ports + 1;
    struct pollfd *sockets = calloc((size_t)max_sockets, sizeof(struct pollfd));
    int *dest_ports = calloc((size_t)max_sockets, sizeof(int));
    if (sockets == NULL || dest_ports == NULL) {
        log_perror("calloc");
        free(sockets);
        free(dest_ports);
        return -1;
    }

    int created = 0;
    int list_index = -1;

    for (int i = 0; i < total_ports; i++) {
        dest_ports[i] = ports[i];
        sockets[i].fd = create_server_socket(ports[i]);
        if (sockets[i].fd < 0) {
            for (int j = 0; j < i; j++) {
                close(sockets[j].fd);
            }
            free(sockets);
            free(dest_ports);
            return -1;
        }
        sockets[i].events = POLLIN;
        created++;
        if (ports[i] == list_port) {
            list_index = i;
        }
    }

    if (list_index == -1) {
        dest_ports[total_ports] = list_port;
        sockets[total_ports].fd = create_server_socket(list_port);
        if (sockets[total_ports].fd < 0) {
            for (int j = 0; j < created; j++) {
                close(sockets[j].fd);
            }
            free(sockets);
            free(dest_ports);
            return -1;
        }
        sockets[total_ports].events = POLLIN;
        list_index = total_ports;
        created++;
    }

    log_server_start(ports, total_ports);

    int result_code = 0;
    while (1) {
        int result = poll(sockets, (nfds_t)created, -1);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            log_perror("poll");
            result_code = -1;
            break;
        }

        for (int i = 0; i < created; i++) {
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

            if (i == list_index) {
                handle_list_request(client_fd, &client, dest_ports[i], ports, total_ports);
            } else {
                handle_client(client_fd, &client, dest_ports[i]);
            }
            close(client_fd);
        }
    }

    for (int i = 0; i < created; i++) {
        close(sockets[i].fd);
    }
    free(sockets);
    free(dest_ports);
    return result_code;
}
