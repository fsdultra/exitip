#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>

#define MAX_PORTS 65536
#define MAX_ACL_RULES 128

typedef struct {
    int items[MAX_PORTS];
    unsigned char seen[MAX_PORTS];
    int count;
} port_list_t;

typedef struct {
    uint32_t network;
    uint32_t mask;
} acl_rule_t;

typedef struct {
    acl_rule_t items[MAX_ACL_RULES];
    int count;
} acl_list_t;

int parse_port_arg(const char *arg, int *out_port);
int port_list_add(port_list_t *list, int port);
int parse_ports_spec(const char *spec, port_list_t *list);
int parse_ipv4_cidr(const char *spec, acl_rule_t *out_rule);

#endif
