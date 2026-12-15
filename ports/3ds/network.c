#include "network.h"
#include <string.h>

/* Restrict POSTs to the known menu endpoint even if config changes. */
#define MENU_URL "https://4doscouoaq5ic5f6kejvwk6wsu0evmza.lambda-url.us-east-2.on.aws/"
static char json[16384]; /* One worker, one request at a time. */

bool live_config(ch_config *cfg, Fetch fetch, char *error)
{
    if (!fetch(CH_CONFIG_URL, NULL, json, sizeof json, error, ERROR_CAP)) return false;
    if (!ch_parse_config(json, cfg)) {
        strcpy(error, "Invalid configuration");
        return false;
    }
    if (strcmp(cfg->menu_url, MENU_URL) || !strcmp(cfg->menu_url, cfg->checkout_url)) {
        strcpy(error, "Menu endpoint changed");
        return false;
    }
    return true;
}

bool live_menu(ch_menu *m, const ch_location *loc, Fetch fetch, char *error)
{
    char body[512];
    memset(m, 0, sizeof *m);
    if (!ch_menu_request(loc, body, sizeof body)) {
        strcpy(error, "Invalid location");
        return false;
    }
    if (!fetch(MENU_URL, body, json, sizeof json, error, ERROR_CAP)) return false;
    if (!ch_parse_menu(json, m)) {
        strcpy(error, "Invalid menu");
        return false;
    }
    if (!(m->flavors.count || m->sandwiches.count || m->coffees.count ||
          (m->types.count && m->salsas.count))) {
        strcpy(error, "No live items available");
        return false;
    }
    return true;
}

#define CHECKOUT_URL "https://47druxc6pc6nxnm4t2bcwakb2i0urqxz.lambda-url.us-east-2.on.aws/"

bool live_checkout(const ch_config *cfg, const char *body, char *link,
                   Fetch fetch, char *error)
{
    link[0] = 0;
    if (strcmp(cfg->checkout_url, CHECKOUT_URL) || !body[0]) {
        strcpy(error, "Check checkout configuration");
        return false;
    }
    if (!fetch(CHECKOUT_URL, body, json, sizeof json, error, ERROR_CAP)) return false;
    const char *short_url = "https://square.link/u/";
    const char *long_url = "https://checkout.square.site/";
    if (ch_parse_link(json, link, CH_URL)) {
        const char *path = NULL;
        if (!strncmp(link, short_url, strlen(short_url))) path = link + strlen(short_url);
        if (!strncmp(link, long_url, strlen(long_url))) path = link + strlen(long_url);
        if (path && *path && *path != '?' && *path != '#') return true;
    }
    link[0] = 0;
    strcpy(error, "Invalid Square checkout link");
    return false;
}
