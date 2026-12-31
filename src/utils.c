#include "utils.h"

#include <errno.h>
#include <stdlib.h>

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
