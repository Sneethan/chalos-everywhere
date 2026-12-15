#ifndef CH_NETWORK_H
#define CH_NETWORK_H
#include "chalos.h"

typedef bool (*Fetch)(const char *url, const char *body, char *out, size_t cap,
                      char *error, size_t error_cap);
#define ERROR_CAP 48
bool live_config(ch_config *cfg, Fetch fetch, char *error);
bool live_menu(ch_menu *menu, const ch_location *location, Fetch fetch, char *error);
bool live_checkout(const ch_config *cfg, const char *body, char *link, Fetch fetch, char *error);
bool fetch_https(const char *url, const char *body, char *out, size_t cap,
                 char *error, size_t error_cap);
#endif
