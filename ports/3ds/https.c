#include "network.h"
#include <curl/curl.h>
#include <stdio.h>
#include <string.h>

typedef struct { char *data; size_t used, cap; } Buffer;

static size_t receive(char *bytes, size_t size, size_t count, void *arg)
{
    Buffer *b = arg;
    if (!size || count > (b->cap - b->used - 1) / size) return 0;
    size_t n = size * count;
    if (memchr(bytes, 0, n)) return 0;
    memcpy(b->data + b->used, bytes, n);
    b->used += n;
    b->data[b->used] = 0;
    return n;
}

static const char *reason(CURLcode code)
{
    switch (code) {
    case CURLE_COULDNT_RESOLVE_HOST: return "DNS failed";
    case CURLE_COULDNT_CONNECT: return "Cannot connect";
    case CURLE_OPERATION_TIMEDOUT: return "Timed out";
    case CURLE_PEER_FAILED_VERIFICATION: return "TLS certificate / clock";
    case CURLE_SSL_CACERT_BADFILE: return "Cannot read root CA";
    case CURLE_SSL_CONNECT_ERROR: return "TLS handshake failed";
    case CURLE_WRITE_ERROR: return "Oversized or binary data";
    default: return "Transfer failed";
    }
}

bool fetch_https(const char *url, const char *body, char *out, size_t cap,
                 char *error, size_t error_cap)
{
    Buffer b = {out, 0, cap};
    struct curl_slist *headers = NULL;
    CURL *c = curl_easy_init();
    CURLcode code = CURLE_FAILED_INIT;
    long status = 0;
    if (!c || !cap) goto done;
    out[0] = 0;
#define SET(key, value) do { code = curl_easy_setopt(c, key, value); if (code) goto done; } while (0)
    SET(CURLOPT_URL, url);
    SET(CURLOPT_USERAGENT, "chalos-cli/0.1");
    SET(CURLOPT_CONNECTTIMEOUT, 6L);
    SET(CURLOPT_TIMEOUT, 10L);
    SET(CURLOPT_NOSIGNAL, 1L);
    SET(CURLOPT_FOLLOWLOCATION, 0L);
    SET(CURLOPT_SSL_VERIFYPEER, 1L);
    SET(CURLOPT_SSL_VERIFYHOST, 2L);
#ifdef __3DS__
    SET(CURLOPT_CAINFO, "romfs:/amazon-root.pem");
#else
    SET(CURLOPT_CAINFO, "ports/3ds/amazon-root.pem");
#endif
    SET(CURLOPT_WRITEFUNCTION, receive);
    SET(CURLOPT_WRITEDATA, &b);
    if (body) {
        headers = curl_slist_append(NULL, "Content-Type: application/json");
        struct curl_slist *both = headers ? curl_slist_append(headers, "Accept: application/json") : NULL;
        if (!both) { code = CURLE_OUT_OF_MEMORY; goto done; }
        headers = both;
        SET(CURLOPT_HTTPHEADER, headers);
        SET(CURLOPT_POSTFIELDS, body);
    }
#undef SET
    code = curl_easy_perform(c);
    if (!code) code = curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
done:
    if (c) curl_easy_cleanup(c);
    curl_slist_free_all(headers);
    if (code) snprintf(error, error_cap, "%s (%d)", reason(code), (int)code);
    else if (status != 200) snprintf(error, error_cap, "HTTP %ld", status);
    else return true;
    return false;
}
