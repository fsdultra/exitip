#include "config.h"

#include "logger.h"
#include "utils.h"

#include <ctype.h>
#include <stdio.h>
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

static int is_list_port_directive(const char *line, const char **value_out) {
    const char *p = line;

    if (p[0] == '-' && p[1] == '-') {
        p += 2;
    }

    if (strncmp(p, "list-port", 9) != 0) {
        return 0;
    }

    const char *rest = p + 9;
    if (*rest != '\0' && !isspace((unsigned char)*rest) && *rest != '=') {
        return 0;
    }

    while (*rest != '\0' && (isspace((unsigned char)*rest) || *rest == '=')) {
        rest++;
    }

    *value_out = rest;
    return 1;
}

int load_ports_from_config(const char *path, port_list_t *list, int *out_list_port) {
    if (path == NULL || list == NULL || out_list_port == NULL) {
        return -1;
    }

    FILE *f = fopen(path, "r");
    if (f == NULL) {
        log_perror(path);
        return -1;
    }

    int list_port = -1;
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

        const char *value = NULL;
        if (is_list_port_directive(p, &value)) {
            int lp = 0;
            if (parse_port_arg(value, &lp) != 0) {
                fprintf(stderr, "%s:%d: invalid list-port: %s\n", path, line_no, value);
                status = -1;
                break;
            }
            list_port = lp;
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
    return 0;
}
