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
    fprintf(out, "Ports can be numbers, comma-separated lists or ranges (e.g. 8080,8081 or 8080-9000).\n\n");
    fprintf(out, "Options:\n");
    fprintf(out, "  -c, --config <file>      Load ports from a configuration file\n");
    fprintf(out, "  -l, --list-port <port>   Port for listing configured ports (default: %d)\n", DEFAULT_LIST_PORT);
    fprintf(out, "  -h, --help               Show this help message\n");
}

int main(int argc, char *argv[]) {
    static const struct option long_options[] = {
        {"config", required_argument, NULL, 'c'},
        {"list-port", required_argument, NULL, 'l'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    const char *config_path = NULL;
    int cli_list_port = -1;
    int opt;

    while ((opt = getopt_long(argc, argv, "c:l:h", long_options, NULL)) != -1) {
        switch (opt) {
        case 'c':
            config_path = optarg;
            break;
        case 'l':
            if (parse_port_arg(optarg, &cli_list_port) != 0) {
                fprintf(stderr, "Invalid port: %s\n", optarg);
                return EXIT_FAILURE;
            }
            break;
        case 'h':
            print_usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        default:
            print_usage(stderr, argv[0]);
            return EXIT_FAILURE;
        }
    }

    static port_list_t ports;
    int list_port = DEFAULT_LIST_PORT;

    if (config_path != NULL) {
        int config_list_port = -1;
        if (load_ports_from_config(config_path, &ports, &config_list_port) != 0) {
            return EXIT_FAILURE;
        }
        if (config_list_port > 0) {
            list_port = config_list_port;
        }
    }

    for (int i = optind; i < argc; i++) {
        if (parse_ports_spec(argv[i], &ports) != 0) {
            fprintf(stderr, "Invalid port specification: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
    }

    if (cli_list_port != -1) {
        list_port = cli_list_port;
    }

    if (ports.count == 0) {
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    return server_run(ports.items, ports.count, list_port) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
