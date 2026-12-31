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

int server_run(const int *ports, int total_ports) {
    struct pollfd *sockets = calloc((size_t)total_ports, sizeof(struct pollfd));
    if (sockets == NULL) {
        log_perror("calloc");
        return -1;
    }

    for (int i = 0; i < total_ports; i++) {
        sockets[i].fd = create_server_socket(ports[i]);
        if (sockets[i].fd < 0) {
            for (int j = 0; j < i; j++) {
                close(sockets[j].fd);
            }
            free(sockets);
            return -1;
        }
        sockets[i].events = POLLIN;
    }

    log_server_start(ports, total_ports);

    while (1) {
        int result = poll(sockets, (nfds_t)total_ports, -1);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            log_perror("poll");
            break;
        }

        for (int i = 0; i < total_ports; i++) {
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

            handle_client(client_fd, &client, ports[i]);
            close(client_fd);
        }
    }

    for (int i = 0; i < total_ports; i++) {
        close(sockets[i].fd);
    }
    free(sockets);
    return 0;
}
