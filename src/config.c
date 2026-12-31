#include "config.h"

#include "logger.h"
#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_nonnegative_int(const char *value, int *out_value) {
    if (value == NULL || *value == '\0' || out_value == NULL) {
        return -1;
    }

    errno = 0;
    char *end = NULL;
    long parsed = strtol(value, &end, 10);
    if (errno != 0 || *end != '\0' || parsed < 0 || parsed > 1000000) {
        return -1;
    }
    *out_value = (int)parsed;
    return 0;
}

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

int load_ports_from_config(const char *path, port_list_t *list, int *out_list_port,
                           int *out_rate_limit, acl_list_t *acl) {
    if (path == NULL || list == NULL || out_list_port == NULL ||
        out_rate_limit == NULL || acl == NULL) {
        return -1;
    }

    FILE *f = fopen(path, "r");
    if (f == NULL) {
        log_perror(path);
        return -1;
    }

    int list_port = -1;
    int rate_limit = 0;
    char line[256];
    int line_no = 0;
    int status = 0;

    while (fgets(line, sizeof(line), f) != NULL) {
        line_no++;

        size_t len = strlen(line);
        if (len > 0 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%d: line too long\n", path, line_no);
            status = -1;
            break;
        }

        char *p = trim(line);
        if (*p == '\0' || *p == '#') {
            continue;
        }

        if (strncmp(p, "list-port", 9) == 0 && isspace((unsigned char)p[9])) {
            char *value = trim(p + 9);
            if (parse_port_arg(value, &list_port) != 0) {
                fprintf(stderr, "%s:%d: invalid list-port: %s\n", path, line_no, value);
                status = -1;
                break;
            }
            continue;
        }

        if (strncmp(p, "rate-limit", 10) == 0 && isspace((unsigned char)p[10])) {
            char *value = trim(p + 10);
            if (parse_nonnegative_int(value, &rate_limit) != 0) {
                fprintf(stderr, "%s:%d: invalid rate-limit: %s\n", path, line_no, value);
                status = -1;
                break;
            }
            continue;
        }

        if (strncmp(p, "allow", 5) == 0 && isspace((unsigned char)p[5])) {
            if (acl->count >= MAX_ACL_RULES) {
                fprintf(stderr, "%s:%d: too many allow rules (maximum: %d)\n",
                        path, line_no, MAX_ACL_RULES);
                status = -1;
                break;
            }
            char *value = trim(p + 5);
            if (parse_ipv4_cidr(value, &acl->items[acl->count]) != 0) {
                fprintf(stderr, "%s:%d: invalid allow address: %s\n", path, line_no, value);
                status = -1;
                break;
            }
            acl->count++;
            continue;
        }

        if (parse_ports_spec(p, list) != 0) {
            fprintf(stderr, "%s:%d: invalid port specification: %s\n", path, line_no, p);
            status = -1;
            break;
        }
    }

    if (status == 0 && ferror(f)) {
        log_perror(path);
        status = -1;
    }

    fclose(f);

    if (status != 0) {
        return -1;
    }

    if (list->count == 0) {
        fprintf(stderr, "%s: no ports configured\n", path);
        return -1;
    }

    *out_list_port = list_port;
    *out_rate_limit = rate_limit;
    return 0;
}
