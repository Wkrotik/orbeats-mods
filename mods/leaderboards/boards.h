// The score lists of ScoreSaber and BeatLeader: addresses, answers, pages, and where a score of your own would stand.
// Plain C with the network behind a function, so tests/leaderboards.c runs it without a PS4.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdio.h>
#include "orbeats_json.h"

enum { BOARD_ROWS = 10, BOARD_BODY = 256 * 1024 };  // The game's list shows ten rows.
enum board_service { SCORESABER, BEATLEADER };
enum board_result { BOARD_OK, BOARD_NONE, BOARD_BUSY, BOARD_OFFLINE, BOARD_ODD, BOARD_CANCELLED };

struct board_job {
    enum board_service service;
    char hash[41], mode[24];
    int difficulty;    // 0 to 4
    int page;          // From 0. Counted from the page of your own score when `around` is set.
    bool around;
    int own;           // Your best score, or 0.
};
struct board_row { int rank, score; bool combo; float accuracy, pp; char name[200]; };
struct board {
    int count, total, special;  // special: the row that is yours, or -1
    bool more;                  // There is a next page.
    struct board_row row[BOARD_ROWS];
};
// Fills `body` with a text that ends with 0. The network, or a test.
typedef enum board_result (*board_fetch)(void *context, const char *url, char *body, size_t size);

static bool board_word(const char *text) {  // Goes into an address: letters and digits only.
    if (!*text) return false;
    for (; *text; text++) if (!((*text >= '0' && *text <= '9') || (*text >= 'a' && *text <= 'z') || (*text >= 'A' && *text <= 'Z'))) return false;
    return true;
}
static int board_page_size(enum board_service service) { return service == SCORESABER ? 12 : 10; }

static bool board_url(char *out, size_t size, const struct board_job *job, int page) {  // From 1; 0 asks ScoreSaber about the chart itself.
    static const char *const names[] = { "Easy", "Normal", "Hard", "Expert", "ExpertPlus" };
    if (strlen(job->hash) != 40 || !board_word(job->hash) || !board_word(job->mode) || job->difficulty < 0 || job->difficulty > 4 || page < 0) return false;
    int n;
    if (job->service == BEATLEADER)
        n = snprintf(out, size, "https://api.beatleader.com/v3/scores/%s/%s/%s/modifiers/global/page?page=%d&count=%d", job->hash, names[job->difficulty], job->mode, page, board_page_size(BEATLEADER));
    else {
        n = snprintf(out, size, "https://scoresaber.com/api/leaderboard/by-hash/%s/%s?difficulty=%d&gameMode=Solo%s", job->hash, page ? "scores" : "info", 1 + 2 * job->difficulty, job->mode);
        if (page && n > 0 && (size_t)n < size) n += snprintf(out + n, size - (size_t)n, "&page=%d", page);
    }
    return n > 0 && (size_t)n < size;
}

// A name from the internet, for a text that understands <tags>: without tags, control characters and characters that turn the text around.
static void board_name(char *out, size_t size, const char *in) {
    size_t n = 0;
    int kept = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && kept < 32;) {
        int length = *p < 0x80 ? 1 : *p >= 0xC2 && *p < 0xE0 ? 2 : *p >= 0xE0 && *p < 0xF0 ? 3 : *p >= 0xF0 && *p < 0xF5 ? 4 : 0;
        unsigned c = length == 1 ? *p : length ? *p & (0x7Fu >> length) : 0;
        for (int i = 1; i < length; i++) { if ((p[i] & 0xC0) != 0x80) { length = 0; break; } c = c << 6 | (p[i] & 63); }
        if (!length || (length == 3 && c < 0x800) || (length == 4 && (c < 0x10000 || c > 0x10FFFF)) || (c >= 0xD800 && c < 0xE000)) { p++; continue; }  // Not UTF-8.
        const bool hidden = c < 32 || (c >= 0x7F && c < 0xA0) || c == 0xAD || c == 0x61C || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF || c >= 0xE0000;
        if (!hidden) {
            const char *instead = c == '<' ? "\xE2\x80\xB9" : c == '>' ? "\xE2\x80\xBA" : NULL;
            size_t m = instead ? 3 : (size_t)length;
            if (n + m + 1 > size) break;
            memcpy(out + n, instead ? instead : (const char *)p, m), n += m, kept++;
        }
        p += length;
    }
    out[n] = 0;
    if (!n) snprintf(out, size, "?");
}

static int board_int(struct json *object, const char *key) {
    const double v = json_num(object, key, -1);
    return v >= 0 && v <= 2147483647.0 ? (int)v : -1;
}
// One answer with scores. The rows are in order; returns how many there are, or -1 when it is something else.
static int board_read(struct json *root, enum board_service service, int most_score, struct board_row *rows, int most, int *total) {
    struct json *list = json_get(root, service == SCORESABER ? "scores" : "data");
    if ((*total = board_int(json_get(root, "metadata"), "total")) < 0 || !list || list->type != '[') return -1;
    int n = 0;
    for (struct json *s = list->child; s && n < most; s = s->next) {
        struct board_row *r = &rows[n];
        struct json *name = json_get(json_get(s, service == SCORESABER ? "leaderboardPlayerInfo" : "player"), "name");
        if ((r->score = board_int(s, "modifiedScore")) < 0 || (r->rank = board_int(s, "rank")) < 1) return -1;
        board_name(r->name, sizeof(r->name), name && name->type == 's' ? name->str : "");
        r->combo = json_true(s, "fullCombo", 0);
        const double pp = json_num(s, "pp", 0), accuracy = service == BEATLEADER ? json_num(s, "accuracy", 0) : most_score > 0 ? (double)r->score / most_score : 0;
        r->pp = pp > 0 && pp < 100000 ? (float)pp : 0;
        r->accuracy = accuracy > 0 && accuracy < 10 ? (float)accuracy : 0;
        n++;
    }
    return n;
}

struct board_reader { board_fetch fetch; void *context; char *body; struct json_reader *json; };  // body: BOARD_BODY bytes

static enum board_result board_get(const struct board_reader *r, const struct board_job *job, int page, struct json **root) {
    char url[256];
    if (!board_url(url, sizeof(url), job, page)) return BOARD_NONE;
    const enum board_result result = r->fetch(r->context, url, r->body, BOARD_BODY);
    if (result != BOARD_OK) return result;
    return (*root = json_parse(r->json, r->body)) ? BOARD_OK : BOARD_ODD;
}

// Ten rows from the `first`th score on (from 0). A service's own pages have another size, so it can take two of them.
static enum board_result board_rows(const struct board_reader *r, const struct board_job *job, int most_score, int first, int want, struct board *out) {
    const int size = board_page_size(job->service);
    out->count = 0;
    for (int page = first / size; page <= (first + want - 1) / size; page++) {
        struct board_row rows[12];
        struct json *root;
        enum board_result result = board_get(r, job, page + 1, &root);
        if (result != BOARD_OK) return result;
        const int n = board_read(root, job->service, most_score, rows, size, &out->total);
        if (n < 0) return BOARD_ODD;
        for (int i = 0; i < n; i++) if (page * size + i >= first && out->count < want) out->row[out->count++] = rows[i];
        if (n < size) break;
    }
    out->more = first + out->count < out->total && out->count == want;
    return BOARD_OK;
}

// How many scores are better than yours. Looks at a few pages only: they are sorted.
static enum board_result board_better(const struct board_reader *r, const struct board_job *job, int *better) {
    const int size = board_page_size(job->service);
    int low = 0, high = 0, total = 0;  // The page is in [low, high].
    *better = 0;
    for (int tries = 0, page = 0; tries < 24; tries++, page = low + (high - low) / 2) {
        struct board_row rows[12];
        struct json *root;
        enum board_result result = board_get(r, job, page + 1, &root);
        if (result != BOARD_OK) return result;
        const int n = board_read(root, job->service, 0, rows, size, &total);
        if (n < 0) return BOARD_ODD;
        if (!tries) high = total > 0 ? (total - 1) / size : 0;
        int above = 0;
        while (above < n && rows[above].score > job->own) above++;
        if (above < n && (above || !page)) { *better = page * size + above; return BOARD_OK; }  // It stands on this page.
        if (above == n && n == size) { low = page + 1; *better = low * size; }  // Further down.
        else if (above == n) { *better = page * size + n; high = page - (n == 0); if (n) return BOARD_OK; }  // After the last one, or behind the end.
        else { high = page - 1; *better = page * size; }  // Further up, or just before this page.
        if (low > high) return BOARD_OK;
    }
    return BOARD_OK;
}

static enum board_result board_load(const struct board_reader *r, const struct board_job *job, struct board *out) {
    memset(out, 0, sizeof(*out));
    out->special = -1;
    int most_score = 0, first = job->page * BOARD_ROWS, better = 0;
    struct json *root;
    enum board_result result;
    if (job->service == SCORESABER) {  // For the accuracy. This also tells whether there is a board.
        if ((result = board_get(r, job, 0, &root)) != BOARD_OK) return result;
        most_score = board_int(root, "maxScore");
    }
    const bool mine = job->around && job->own > 0;
    if (mine) {
        if ((result = board_better(r, job, &better)) != BOARD_OK) return result;
        const int top = better > 4 ? better - 4 : 0;
        first = top + job->page * BOARD_ROWS;
        if (first < 0) first = 0;
        if (first > better) first--;  // Your row takes a place of its own.
    }
    const bool here = mine && better >= first && better < first + BOARD_ROWS;
    if ((result = board_rows(r, job, most_score, first, BOARD_ROWS - here, out)) != BOARD_OK) return result;
    if (here && better - first <= out->count) {
        const int at = better - first;
        memmove(&out->row[at + 1], &out->row[at], sizeof(out->row[0]) * (size_t)(out->count - at));
        out->row[at] = (struct board_row){ .rank = better + 1, .score = job->own, .accuracy = most_score > 0 ? (float)job->own / (float)most_score : 0, .name = "You" };
        out->count++, out->special = at;
    }
    return out->count ? BOARD_OK : BOARD_NONE;
}

// As ScoreSaber writes it on PC: the name, then the accuracy and the points in small.
static void board_text(char *out, size_t size, const struct board_row *row, bool details) {
    int n = snprintf(out, size, "%s", row->name);
    if (details && row->accuracy > 0 && n > 0 && (size_t)n < size) n += snprintf(out + n, size - (size_t)n, " <size=75%%><color=#FFD42A>%.2f%%</color></size>", (double)row->accuracy * 100);
    if (details && row->pp > 0 && n > 0 && (size_t)n < size) snprintf(out + n, size - (size_t)n, " <size=75%%><color=#8992E8>%.0fpp</color></size>", (double)row->pp);
}
