#ifndef UTILS_H
#define UTILS_H

#define MAX_PORTS 65536

typedef struct {
    int items[MAX_PORTS];
    unsigned char seen[MAX_PORTS];
    int count;
} port_list_t;

int parse_port_arg(const char *arg, int *out_port);
int port_list_add(port_list_t *list, int port);
int parse_ports_spec(const char *spec, port_list_t *list);

#endif
