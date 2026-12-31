#include "utils.h"

#include "logger.h"

#include <ctype.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *str) {
    while (*str != '\0' && isspace((unsigned char)*str)) {
        str++;
    }

    if (*str == '\0') {
        return str;
    }

    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }

    return str;
}

int parse_port_arg(const char *arg, int *out_port) {
    if (arg == NULL || *arg == '\0' || out_port == NULL) {
        return -1;
    }

    errno = 0;
    char *end = NULL;
    long port = strtol(arg, &end, 10);

    if (errno != 0 || *end != '\0' || port < 1 || port > 65535) {
        return -1;
    }

    *out_port = (int)port;
    return 0;
}

int port_list_add(port_list_t *list, int port) {
    if (list == NULL || port < 1 || port > 65535 || list->count >= MAX_PORTS) {
        return -1;
    }

    if (list->seen[port]) {
        return 0;
    }

    list->items[list->count++] = port;
    list->seen[port] = 1;
    return 0;
}

int parse_ports_spec(const char *spec, port_list_t *list) {
    if (spec == NULL || list == NULL) {
        return -1;
    }

    char *copy = strdup(spec);
    if (copy == NULL) {
        log_perror("strdup");
        return -1;
    }

    char *cursor = copy;
    int status = 0;

    while (1) {
        char *comma = strchr(cursor, ',');
        if (comma != NULL) {
            *comma = '\0';
        }

        char *token = trim(cursor);
        if (*token == '\0') {
            status = -1;
            break;
        }

        char *dash = strchr(token, '-');
        if (dash != NULL) {
            if (strchr(dash + 1, '-') != NULL) {
                status = -1;
                break;
            }

            *dash = '\0';
            char *start_str = trim(token);
            char *end_str = trim(dash + 1);
            int start = 0, end = 0;

            if (parse_port_arg(start_str, &start) != 0 ||
                parse_port_arg(end_str, &end) != 0 ||
                start > end) {
                status = -1;
                break;
            }

            for (int p = start; p <= end; p++) {
                if (port_list_add(list, p) != 0) {
                    status = -1;
                    break;
                }
            }
            if (status != 0) {
                break;
            }
        } else {
            int port = 0;
            if (parse_port_arg(token, &port) != 0 || port_list_add(list, port) != 0) {
                status = -1;
                break;
            }
        }

        if (comma == NULL) {
            break;
        }
        cursor = comma + 1;
    }

    free(copy);
    return status;
}

int parse_ipv4_cidr(const char *spec, acl_rule_t *out_rule) {
    if (spec == NULL || *spec == '\0' || out_rule == NULL) {
        return -1;
    }

    char *copy = strdup(spec);
    if (copy == NULL) {
        log_perror("strdup");
        return -1;
    }

    char *slash = strchr(copy, '/');
    int prefix = 32;
    if (slash != NULL) {
        *slash = '\0';
        char *end = NULL;
        errno = 0;
        long parsed = strtol(slash + 1, &end, 10);
        if (errno != 0 || *copy == '\0' || *(slash + 1) == '\0' ||
            *end != '\0' || parsed < 0 || parsed > 32) {
            free(copy);
            return -1;
        }
        prefix = (int)parsed;
    }

    struct in_addr address;
    if (inet_pton(AF_INET, copy, &address) != 1) {
        free(copy);
        return -1;
    }
    free(copy);

    uint32_t mask = prefix == 0 ? 0U : UINT32_MAX << (32 - prefix);
    uint32_t network = ntohl(address.s_addr) & mask;
    out_rule->network = network;
    out_rule->mask = mask;
    return 0;
}
