#ifndef SERVER_H
#define SERVER_H

#include <netinet/in.h>

#include "utils.h"

#define DEFAULT_LIST_PORT 65535

typedef struct {
    const int *ports;
    int total_ports;
    int list_port;
    struct in_addr bind_addr;
    int source_port;
    int json;
    int quiet;
    int rate_limit;
    const acl_list_t *acl;
    const char *config_path;
} server_options_t;

int server_run(const server_options_t *options);

#endif
