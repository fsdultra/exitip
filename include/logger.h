#ifndef LOGGER_H
#define LOGGER_H

void log_server_start(const int *ports, int total_ports);
void log_connection(const char *ip, int source_port, int destination_port);
void log_perror(const char *msg);

#endif
