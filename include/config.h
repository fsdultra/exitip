#ifndef CONFIG_H
#define CONFIG_H

#include "utils.h"

int load_ports_from_config(const char *path, port_list_t *list, int *out_list_port,
                           int *out_rate_limit, acl_list_t *acl);

#endif
