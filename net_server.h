#ifndef NET_SERVER_H
#define NET_SERVER_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

bool net_server_start(int port);
void net_server_stop(void);
bool net_server_is_running(void);
int net_server_run_blocking(int port);
void net_server_get_local_ip(char *buf, size_t max_len);

#ifdef __cplusplus
}
#endif

#endif
