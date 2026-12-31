#ifndef NET_SERVER_H
#define NET_SERVER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Avvia il server HTTP per client tablet in un thread in background sulla porta indicata (es. 8765) */
bool net_server_start(int port);

/* Ferma il server HTTP in background */
void net_server_stop(void);

/* Ritorna true se il server e' attualmente in ascolto */
bool net_server_is_running(void);

/* Esegue il server in modalita' bloccante da riga di comando (es. ./stem_splitter --server) */
int net_server_run_blocking(int port);

#ifdef __cplusplus
}
#endif

#endif
