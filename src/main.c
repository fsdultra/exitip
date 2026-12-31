#include "config.h"
#include "logger.h"
#include "server.h"
#include "utils.h"

#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef PW_VERSION
#define PW_VERSION "1.0.0"
#endif

static void print_usage(FILE *out, const char *prog) {
    fprintf(out, "Usage: %s -p <ports> [-p <ports>...] [-l <port>]\n", prog);
    fprintf(out, "       %s -c <file> [-l <port>]\n\n", prog);
    fprintf(out, "Options:\n");
    fprintf(out, "  -p, --port <ports>       Test ports: single, comma-separated or range\n");
    fprintf(out, "                           (repeatable, e.g. -p 8080 -p 9000-9010)\n");
    fprintf(out, "  -c, --config <file>      Load test ports from config file (cannot be used with -p)\n");
    fprintf(out, "  -l, --list-port <port>   Port for listing configured ports (default: %d)\n", DEFAULT_LIST_PORT);
    fprintf(out, "  -v, --version            Show program version\n");
    fprintf(out, "  -h, --help               Show this help message\n");
}

int main(int argc, char *argv[]) {
    static const struct option long_options[] = {
        {"port", required_argument, NULL, 'p'},
        {"config", required_argument, NULL, 'c'},
        {"list-port", required_argument, NULL, 'l'},
        {"version", no_argument, NULL, 'v'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    static port_list_t ports;
    const char *config_path = NULL;
    int cli_list_port = -1;
    int opt;

    while ((opt = getopt_long(argc, argv, "p:c:l:vh", long_options, NULL)) != -1) {
        switch (opt) {
        case 'p':
            if (parse_ports_spec(optarg, &ports) != 0) {
                fprintf(stderr, "Invalid port specification: %s\n", optarg);
                return EXIT_FAILURE;
            }
            break;
        case 'c':
            config_path = optarg;
            break;
        case 'l':
            if (parse_port_arg(optarg, &cli_list_port) != 0) {
                fprintf(stderr, "Invalid port: %s\n", optarg);
                return EXIT_FAILURE;
            }
            break;
        case 'v':
            printf("pw %s\n", PW_VERSION);
            return EXIT_SUCCESS;
        case 'h':
            print_usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        default:
            print_usage(stderr, argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (optind < argc) {
        fprintf(stderr, "Unexpected argument: %s (use -p to specify ports)\n", argv[optind]);
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    int list_port = DEFAULT_LIST_PORT;

    if (config_path != NULL) {
        if (ports.count > 0) {
            fprintf(stderr, "Cannot combine -p/--port with -c/--config\n");
            return EXIT_FAILURE;
        }
        int config_list_port = -1;
        if (load_ports_from_config(config_path, &ports, &config_list_port) != 0) {
            return EXIT_FAILURE;
        }
        if (config_list_port > 0) {
            list_port = config_list_port;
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
