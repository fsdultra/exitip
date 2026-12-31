#ifndef SERVER_H
#define SERVER_H

#define DEFAULT_LIST_PORT 65535

int server_run(const int *ports, int total_ports, int list_port);

#endif
