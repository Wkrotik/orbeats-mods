// Downloads a small text over HTTPS with the PS4's own library. Only for the mod's thread. Certificates, their dates and the server's name are checked.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "boards.h"
#include "ps4_http.h"

struct http { int pool, ssl, http, form; };  // One for each list. The game's own network is left alone.
struct http_job { struct http *http; bool (*cancelled)(void); uint64_t until; };

static bool http_ok(const char *what, int result) {
    if (result < 0) bs_log("network: %s %#x", what, (unsigned)result);
    return result >= 0;
}
static void http_close(struct http *h) {
    if (h->form >= 0) sceHttpDeleteTemplate(h->form);
    if (h->http >= 0) sceHttpTerm(h->http);
    if (h->ssl >= 0) sceSslTerm(h->ssl);
    if (h->pool >= 0) sceNetPoolDestroy(h->pool);
    *h = (struct http){ -1, -1, -1, -1 };
}
static bool http_open(struct http *h) {
    static const uint32_t modules[] = { 0x8000001c, 0x8000000b, 0x8000000a };  // Net, Ssl, Http. They stay loaded: others use them, too.
    *h = (struct http){ -1, -1, -1, -1 };
    for (int i = 0; i < 3; i++)
        if (sceSysmoduleIsLoadedInternal(modules[i]) != 0 && !http_ok("module", sceSysmoduleLoadModuleInternal(modules[i]))) return false;
    if (http_ok("pool", h->pool = sceNetPoolCreate("OrBeatsBoards", 1024 * 1024, 0)) && http_ok("ssl", h->ssl = sceSslInit(1024 * 1024))
        && http_ok("http", h->http = sceHttpInit(h->pool, h->ssl, 1024 * 1024)) && http_ok("form", h->form = sceHttpCreateTemplate(h->http, "OrBeats-Leaderboards", 2, 0))
        && http_ok("certificates", sceHttpsEnableOption(h->form, 0xbd))  // Signature, server name, both dates, a known authority, and SNI.
        && http_ok("redirect", sceHttpSetAutoRedirect(h->form, 0)) && http_ok("auth", sceHttpSetAuthEnabled(h->form, 0))
        && http_ok("cookies", sceHttpSetCookieEnabled(h->form, 0)) && http_ok("gzip", sceHttpSetInflateGZIPEnabled(h->form, 0))
        && http_ok("wait", sceHttpSetResolveTimeOut(h->form, 3000000)) && http_ok("wait", sceHttpSetConnectTimeOut(h->form, 3000000))
        && http_ok("wait", sceHttpSetSendTimeOut(h->form, 3000000)) && http_ok("wait", sceHttpSetRecvTimeOut(h->form, 5000000))) return true;
    http_close(h);
    return false;
}

static enum board_result http_read(struct http_job *job, int request, char *body, size_t size) {
    int status = 0;
    size_t used = 0;
    if (!http_ok("header", sceHttpAddRequestHeader(request, "Accept", "application/json", 0)) || !http_ok("header", sceHttpAddRequestHeader(request, "Accept-Encoding", "identity", 0))) return BOARD_OFFLINE;
    if (!http_ok("send", sceHttpSendRequest(request, NULL, 0))) {
        int error = 0;
        uint32_t detail = 0;
        if (sceHttpsGetSslError(request, &error, &detail) == 0 && error) bs_log("network: certificate %#x, %#x", (unsigned)error, (unsigned)detail);
        return BOARD_OFFLINE;
    }
    if (!http_ok("status", sceHttpGetStatusCode(request, &status))) return BOARD_OFFLINE;
    if (status != 200) {
        bs_log("the server answers %d", status);
        return status == 404 ? BOARD_NONE : status == 429 ? BOARD_BUSY : BOARD_ODD;
    }
    for (;;) {
        if (job->cancelled()) return BOARD_CANCELLED;
        if (sceKernelGetProcessTime() > job->until) return BOARD_OFFLINE;
        if (used + 1 >= size) return BOARD_ODD;
        const size_t left = size - 1 - used;
        const int n = sceHttpReadData(request, body + used, left < 16384 ? (uint32_t)left : 16384);
        if (!http_ok("read", n)) return BOARD_OFFLINE;
        if ((size_t)n > left) return BOARD_ODD;
        if (!n) break;
        used += (size_t)n;
    }
    body[used] = 0;
    return memchr(body, 0, used) ? BOARD_ODD : BOARD_OK;
}
static enum board_result http_fetch(void *context, const char *url, char *body, size_t size) {
    struct http_job *job = context;
    if (job->cancelled()) return BOARD_CANCELLED;
    if (sceKernelGetProcessTime() > job->until) return BOARD_OFFLINE;
    enum board_result result = BOARD_OFFLINE;
    const int connection = sceHttpCreateConnection(job->http->form, strstr(url, "beatleader") ? "api.beatleader.com" : "scoresaber.com", "https", 443, 0);
    if (!http_ok("connection", connection)) return result;
    const int request = sceHttpCreateRequestWithURL(connection, 0, url, 0);
    if (http_ok("request", request)) result = http_read(job, request, body, size), sceHttpDeleteRequest(request);
    sceHttpDeleteConnection(connection);
    return result;
}
