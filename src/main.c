#include "config.h"
#include "logger.h"
#include "server.h"
#include "utils.h"

#include <arpa/inet.h>
#include <errno.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef EXITIP_VERSION
#define EXITIP_VERSION "1.4.0"
#endif

static void print_usage(FILE *out, const char *prog) {
    fprintf(out, "Usage: %s -p <ports> [-p <ports>...] [options]\n", prog);
    fprintf(out, "       %s -c <file> [options]\n\n", prog);
    fprintf(out, "Options:\n");
    fprintf(out, "  -p, --port <ports>       Test ports: single, comma-separated or range\n");
    fprintf(out, "                           (repeatable, e.g. -p 8080 -p 9000-9010)\n");
    fprintf(out, "  -c, --config <file>      Load test ports from config file (cannot be used with -p)\n");
    fprintf(out, "  -l, --list-port <port>   Port for listing configured ports (default: %d)\n", DEFAULT_LIST_PORT);
    fprintf(out, "  -b, --bind <ip>          IPv4 address to listen on (default: 0.0.0.0)\n");
    fprintf(out, "  -s, --source-port        Include client source port in plain text (ip:port)\n");
    fprintf(out, "  -j, --json               Output responses in JSON format\n");
    fprintf(out, "  -q, --quiet              Suppress per-connection logs (startup/errors still shown)\n");
    fprintf(out, "  -r, --rate-limit <n>     Maximum connections per client IP per minute (0: disabled)\n");
    fprintf(out, "  -v, --version            Show program version\n");
    fprintf(out, "  -h, --help               Show this help message\n");
}

int main(int argc, char *argv[]) {
    static const struct option long_options[] = {
        {"port", required_argument, NULL, 'p'},
        {"config", required_argument, NULL, 'c'},
        {"list-port", required_argument, NULL, 'l'},
        {"bind", required_argument, NULL, 'b'},
        {"source-port", no_argument, NULL, 's'},
        {"json", no_argument, NULL, 'j'},
        {"quiet", no_argument, NULL, 'q'},
        {"rate-limit", required_argument, NULL, 'r'},
        {"version", no_argument, NULL, 'v'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    static port_list_t ports;
    const char *config_path = NULL;
    int cli_list_port = -1;
    struct in_addr bind_addr;
    int source_port = 0;
    int json_output = 0;
    int quiet = 0;
    int cli_rate_limit = -1;
    int opt;

    bind_addr.s_addr = htonl(INADDR_ANY);

    while ((opt = getopt_long(argc, argv, "p:c:l:b:sqjr:vh", long_options, NULL)) != -1) {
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
        case 'b':
            if (inet_pton(AF_INET, optarg, &bind_addr) != 1) {
                fprintf(stderr, "Invalid bind IPv4 address: %s\n", optarg);
                return EXIT_FAILURE;
            }
            break;
        case 's':
            source_port = 1;
            break;
        case 'j':
            json_output = 1;
            break;
        case 'q':
            quiet = 1;
            break;
        case 'r': {
            char *end = NULL;
            errno = 0;
            long value = strtol(optarg, &end, 10);
            if (errno != 0 || *optarg == '\0' || *end != '\0' ||
                value < 0 || value > 1000000) {
                fprintf(stderr, "Invalid rate limit: %s\n", optarg);
                return EXIT_FAILURE;
            }
            cli_rate_limit = (int)value;
            break;
        }
        case 'v':
            printf("exitip %s\n", EXITIP_VERSION);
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
    int rate_limit = 0;
    acl_list_t acl = {0};
    static const char default_config_path[] = "/etc/exitip/exitip.conf";

    if (config_path == NULL && ports.count == 0) {
        config_path = default_config_path;
    }

    if (config_path != NULL) {
        if (ports.count > 0) {
            fprintf(stderr, "Cannot combine -p/--port with -c/--config\n");
            return EXIT_FAILURE;
        }
        int config_list_port = -1;
        int config_rate_limit = 0;
        if (load_ports_from_config(config_path, &ports, &config_list_port,
                                   &config_rate_limit, &acl) != 0) {
            if (config_path == default_config_path) {
                fprintf(stderr, "No ports were provided and default config is unavailable: %s\n",
                        default_config_path);
            }
            return EXIT_FAILURE;
        }
        if (config_list_port > 0) {
            list_port = config_list_port;
        }
        rate_limit = config_rate_limit;
    }

    if (cli_list_port != -1) {
        list_port = cli_list_port;
    }
    if (cli_rate_limit != -1) {
        rate_limit = cli_rate_limit;
    }

    if (ports.count == 0) {
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    server_options_t options = {
        .ports = ports.items,
        .total_ports = ports.count,
        .list_port = list_port,
        .bind_addr = bind_addr,
        .source_port = source_port,
        .json = json_output,
        .quiet = quiet,
        .rate_limit = rate_limit,
        .acl = &acl,
        .config_path = config_path
    };

    return server_run(&options) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
