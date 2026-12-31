#include "config.h"
#include "logger.h"
#include "server.h"
#include "utils.h"

#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

static void print_usage(FILE *out, const char *prog) {
    fprintf(out, "Usage: %s [options] <port1> [port2] [port3]...\n", prog);
    fprintf(out, "\n");
    fprintf(out, "Options:\n");
    fprintf(out, "  -c, --config <file>      Load ports from a configuration file\n");
    fprintf(out, "  -l, --list-port <port>   Port for listing configured ports (default: %d)\n", DEFAULT_LIST_PORT);
    fprintf(out, "  -h, --help               Show this help message\n");
}

static int ensure_capacity(int **ports, int *capacity, int needed) {
    if (*capacity >= needed) {
        return 0;
    }

    int new_capacity = *capacity == 0 ? 4 : *capacity;
    while (new_capacity < needed) {
        new_capacity *= 2;
    }

    int *new_ports = realloc(*ports, (size_t)new_capacity * sizeof(int));
    if (new_ports == NULL) {
        log_perror("realloc");
        return -1;
    }

    *ports = new_ports;
    *capacity = new_capacity;
    return 0;
}

static int append_port(int **ports, int *count, int *capacity, int port) {
    if (ensure_capacity(ports, capacity, *count + 1) != 0) {
        return -1;
    }
    (*ports)[(*count)++] = port;
    return 0;
}

static int append_ports(int **ports, int *count, int *capacity, const int *src, int src_count) {
    if (ensure_capacity(ports, capacity, *count + src_count) != 0) {
        return -1;
    }
    for (int i = 0; i < src_count; i++) {
        (*ports)[(*count)++] = src[i];
    }
    return 0;
}

int main(int argc, char *argv[]) {
    static const struct option long_options[] = {
        {"config", required_argument, NULL, 'c'},
        {"list-port", required_argument, NULL, 'l'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    int *ports = NULL;
    int total_ports = 0;
    int capacity = 0;
    int list_port = DEFAULT_LIST_PORT;
    int list_port_cli_set = 0;
    int opt;

    while ((opt = getopt_long(argc, argv, "c:l:h", long_options, NULL)) != -1) {
        switch (opt) {
        case 'c': {
            int *config_ports = NULL;
            int config_count = 0;
            int config_list_port = -1;
            if (load_ports_from_config(optarg, &config_ports, &config_count, &config_list_port) != 0) {
                free(ports);
                return EXIT_FAILURE;
            }
            if (append_ports(&ports, &total_ports, &capacity, config_ports, config_count) != 0) {
                free(config_ports);
                free(ports);
                return EXIT_FAILURE;
            }
            free(config_ports);
            if (config_list_port > 0 && !list_port_cli_set) {
                list_port = config_list_port;
            }
            break;
        }
        case 'l':
            if (parse_port_arg(optarg, &list_port) != 0) {
                fprintf(stderr, "Invalid port: %s\n", optarg);
                free(ports);
                return EXIT_FAILURE;
            }
            list_port_cli_set = 1;
            break;
        case 'h':
            print_usage(stdout, argv[0]);
            free(ports);
            return EXIT_SUCCESS;
        default:
            print_usage(stderr, argv[0]);
            free(ports);
            return EXIT_FAILURE;
        }
    }

    for (int i = optind; i < argc; i++) {
        int port = 0;
        if (parse_port_arg(argv[i], &port) != 0) {
            fprintf(stderr, "Invalid port: %s\n", argv[i]);
            free(ports);
            return EXIT_FAILURE;
        }
        if (append_port(&ports, &total_ports, &capacity, port) != 0) {
            free(ports);
            return EXIT_FAILURE;
        }
    }

    if (total_ports == 0) {
        print_usage(stderr, argv[0]);
        free(ports);
        return EXIT_FAILURE;
    }

    int rc = server_run(ports, total_ports, list_port);
    free(ports);
    return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
