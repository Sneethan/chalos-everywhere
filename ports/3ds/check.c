/* Explicit host-side live check. Never run from the offline test suite. */
#include "network.h"
#include <curl/curl.h>
#include <stdio.h>

int main(void)
{
    static ch_config cfg;
    static ch_menu menu;
    char error[ERROR_CAP];
    if (curl_global_init(CURL_GLOBAL_DEFAULT)) return 1;
    int failed = !live_config(&cfg, fetch_https, error);
    if (failed) puts(error);
    else for (size_t i = 0; i < cfg.count; ++i) {
        bool ok = live_menu(&menu, &cfg.locations[i], fetch_https, error);
        printf("%s: %s\n", cfg.locations[i].id, ok ? "OK" : error);
        if (!ok) failed = 1;
    }
    curl_global_cleanup();
    return failed;
}
