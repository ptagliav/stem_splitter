#ifndef LYRICS_NET_H
#define LYRICS_NET_H

char *lyrics_net_fetch(const char *artist, const char *title);
char *lyrics_net_fetch_synced(const char *artist, const char *title);

#endif

