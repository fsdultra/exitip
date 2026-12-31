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

int load_ports_from_config(const char *path, int **out_ports, int *out_count) {
    if (path == NULL || out_ports == NULL || out_count == NULL) {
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
    return 0;
}
