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

int load_ports_from_config(const char *path, int **out_ports, int *out_count, int *out_list_port) {
    if (path == NULL || out_ports == NULL || out_count == NULL || out_list_port == NULL) {
        return -1;
    }

    FILE *f = fopen(path, "r");
    if (f == NULL) {
        log_perror(path);
        return -1;
    }

    int *ports = NULL;
    int count = 0;
    int capacity = 0;
    int list_port = -1;
    char line[256];
    int line_no = 0;

    while (fgets(line, sizeof(line), f) != NULL) {
        line_no++;

        size_t len = strlen(line);
        if (len > 0 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%d: line too long\n", path, line_no);
            free(ports);
            fclose(f);
            return -1;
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
                free(ports);
                fclose(f);
                return -1;
            }
            list_port = lp;
            continue;
        }

        int port = 0;
        if (parse_port_arg(p, &port) != 0) {
            fprintf(stderr, "%s:%d: invalid port: %s\n", path, line_no, p);
            free(ports);
            fclose(f);
            return -1;
        }

        if (count == capacity) {
            int new_capacity = capacity == 0 ? 4 : capacity * 2;
            int *new_ports = realloc(ports, (size_t)new_capacity * sizeof(int));
            if (new_ports == NULL) {
                log_perror("realloc");
                free(ports);
                fclose(f);
                return -1;
            }
            ports = new_ports;
            capacity = new_capacity;
        }

        ports[count++] = port;
    }

    if (ferror(f)) {
        log_perror(path);
        free(ports);
        fclose(f);
        return -1;
    }

    fclose(f);

    if (count == 0) {
        fprintf(stderr, "%s: no ports configured\n", path);
        free(ports);
        return -1;
    }

    *out_ports = ports;
    *out_count = count;
    *out_list_port = list_port;
    return 0;
}
