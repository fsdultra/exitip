#include "logger.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <errno.h>

static void get_timestamp(char *buffer, size_t size) {
    time_t now = time(NULL);
    struct tm local_time;

    if (localtime_r(&now, &local_time) == NULL) {
        snprintf(buffer, size, "unknown");
        return;
    }

    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &local_time);
}

void log_server_start(const int *ports, int total_ports) {
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));

    printf("[%s] server listening ports=", timestamp);
    for (int i = 0; i < total_ports; i++) {
        printf("%s%d", i ? "," : "", ports[i]);
    }
    printf("\n");
    fflush(stdout);
}

void log_connection(const char *ip, int source_port, int destination_port) {
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));

    printf("[%s] tcp src=%s sport=%d dport=%d\n", timestamp, ip, source_port, destination_port);
    fflush(stdout);
}

void log_perror(const char *msg) {
    fprintf(stderr, "%s: %s\n", msg, strerror(errno));
    fflush(stderr);
}
