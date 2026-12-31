#include "logger.h"
#include "server.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <port1> [port2] [port3]...\n", argv[0]);
        return EXIT_FAILURE;
    }

    int total_ports = argc - 1;
    int *ports = calloc((size_t)total_ports, sizeof(int));
    if (ports == NULL) {
        log_perror("calloc");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < total_ports; i++) {
        if (parse_port_arg(argv[i + 1], &ports[i]) != 0) {
            fprintf(stderr, "Invalid port: %s\n", argv[i + 1]);
            free(ports);
            return EXIT_FAILURE;
        }
    }

    int rc = server_run(ports, total_ports);
    free(ports);
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
