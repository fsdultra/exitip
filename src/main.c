#include "config.h"
#include "logger.h"
#include "server.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s <port1> [port2] [port3]...\n", prog);
    fprintf(stderr, "       %s -c <config_file>\n", prog);
}

int main(int argc, char *argv[]) {
    int *ports = NULL;
    int total_ports = 0;
    int ports_allocated = 0;

    if (argc == 3 && strcmp(argv[1], "-c") == 0) {
        if (load_ports_from_config(argv[2], &ports, &total_ports) != 0) {
            return EXIT_FAILURE;
        }
        ports_allocated = 1;
    } else if (argc >= 2) {
        total_ports = argc - 1;
        ports = calloc((size_t)total_ports, sizeof(int));
        if (ports == NULL) {
            log_perror("calloc");
            return EXIT_FAILURE;
        }
        ports_allocated = 1;

        for (int i = 0; i < total_ports; i++) {
            if (parse_port_arg(argv[i + 1], &ports[i]) != 0) {
                fprintf(stderr, "Invalid port: %s\n", argv[i + 1]);
                free(ports);
                return EXIT_FAILURE;
            }
        }
    } else {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    int rc = server_run(ports, total_ports);
    if (ports_allocated) {
        free(ports);
    }
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
