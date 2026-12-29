// For mods whose options are files in a folder, or a picture: small text files, and rows of the Mods page with code behind them.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"

struct bs_setting {
    const char *name;                       // NULL ends the list
    void (*value)(char *out, size_t size);  // writes the current value as text; a switch writes On or Off
    union {
        void (*step)(int direction);        // 1: next value, -1: previous one. The mod saves it. Called on the game's main thread
        void (*picture)(void *image);       // for is_picture: gets a UnityEngine.UI.RawImage to fill, every time it is shown
    };
    bool is_switch;                         // shown as a switch, not as < value >
    bool is_picture;                        // a 16:9 picture below the rows, the last in the list. Needs no value
    bool at_start;                          // works from the next start of the game on. The page says so once it is changed
};
struct bs_settings {
    char mark[16];                          // BS_SETTINGS_MARK
    const char *title;                      // the text on the mod's button
    struct bs_setting list[];
};
#define BS_SETTINGS_NAME "bsmod_settings_v3"
#define BS_SETTINGS_MARK "bsmod-settings3"
#define BS_SETTINGS(id, title, ...) const struct bs_settings id = { BS_SETTINGS_MARK, title, { __VA_ARGS__, { .name = NULL } } }

// ---- One file out of a folder, or none

enum { BS_FILES = 512, BS_NAME = 64 };
struct bs_pick {
    const char *folder, *ending, *none;   // none: how "no file" is called
    const char *more[2];                  // choices besides the files; "(" comes before every letter
    char now[BS_NAME];                    // file name without its ending; empty: none
    char file[BS_FILES][BS_NAME];
    int count;
};

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
static bool bs_read_text(const char *path, char *out, size_t size) {
    size_t len = 0;
    int64_t n;
    int fd = sceKernelOpen(path, 0, 0);
    out[0] = 0;
    if (fd < 0) return false;
    while (len < size - 1 && (n = (int64_t)sceKernelRead(fd, out + len, size - 1 - len)) > 0) len += (size_t)n;
    sceKernelClose(fd);
    out[len] = 0;
    if (len == size - 1) { bs_log("%s: too large", path); return false; }
    return len > 0;
}

static void bs_write_text(const char *path, const char *text) {
    int fd = bs_create(path);
    if (fd < 0) { bs_log("cannot write %s", path); return; }
    sceKernelWrite(fd, text, strlen(text));
    sceKernelClose(fd);
}

// shortcut: 512 files per folder and names up to 63 characters, the rest is left out; raise when someone has more
static void add(struct bs_pick *p, const char *name, size_t len) {
    if (p->count == BS_FILES) return;
    char item[BS_NAME] = { 0 };
    memcpy(item, name, len);
    int i = p->count++;
    for (; i > 0 && strcmp(p->file[i - 1], item) > 0; i--) memcpy(p->file[i], p->file[i - 1], BS_NAME);
    memcpy(p->file[i], item, BS_NAME);
}
static void list(struct bs_pick *p) {
    p->count = 0;
    for (int i = 0; i < 2 && p->more[i]; i++) add(p, p->more[i], strlen(p->more[i]));
    int fd = sceKernelOpen(p->folder, 0x20000, 0);  // read a directory
    if (fd < 0) return;
    static char buf[4096];
    int got, end = (int)strlen(p->ending);
    while ((got = sceKernelGetdents(fd, buf, sizeof(buf))) > 0) {
        for (int at = 0; at + 8 < got;) {
            int reclen = *(uint16_t *)(buf + at + 4), len = *(uint8_t *)(buf + at + 7);
            const char *name = buf + at + 8;
            at += reclen ? reclen : got;
            if (len <= end || len - end >= BS_NAME || name[0] == '.' || memcmp(name + len - end, p->ending, (size_t)end) ) continue;
            add(p, name, (size_t)(len - end));
        }
    }
    sceKernelClose(fd);
}

// The order is: none, then the files by name, then none again. Works too when the picked file is gone.
static void bs_pick_step(struct bs_pick *p, int direction) {
    list(p);  // files sent while the game runs count too
    int i = direction > 0 ? 0 : p->count - 1;
    if (p->now[0] && direction > 0) while (i < p->count && strcmp(p->file[i], p->now) <= 0) i++;
    if (p->now[0] && direction < 0) while (i >= 0 && strcmp(p->file[i], p->now) >= 0) i--;
    if (i >= 0 && i < p->count) memcpy(p->now, p->file[i], BS_NAME); else memset(p->now, 0, BS_NAME);
}

static bool bs_pick_any(struct bs_pick *p, char out[BS_NAME]) {  // Any of the files. False when there is none.
    list(p);
    const int more = !p->more[0] ? 0 : p->more[1] ? 2 : 1;
    if (p->count <= more) return false;
    static uint64_t state;
    state = (state ^ sceKernelGetProcessTime()) * 0x9E3779B97F4A7C15u + 1;  // Frames come at even times, so the clock alone would repeat itself.
    for (uint64_t i = state >> 33;; i++) {
        const char *one = p->file[i % (uint64_t)p->count];
        if ((more > 0 && !strcmp(one, p->more[0])) || (more > 1 && !strcmp(one, p->more[1]))) continue;
        memcpy(out, one, BS_NAME);
        return true;
    }
}

static void bs_pick_value(const struct bs_pick *p, char *out, size_t size) { snprintf(out, size, "%s", p->now[0] ? p->now : p->none); }

// Two picks are two lines of a file. False when nothing was saved yet.
static bool bs_two_lines(char *text, struct bs_pick *a, struct bs_pick *b) {
    char *second = strchr(text, '\n');
    if (!second) return false;
    *second++ = 0;
    second[strcspn(second, "\n")] = 0;
    if (strlen(text) < BS_NAME) strcpy(a->now, text);
    if (strlen(second) < BS_NAME) strcpy(b->now, second);
    return true;
}
static bool bs_picks_load(const char *path, struct bs_pick *a, struct bs_pick *b) {
    char text[2 * BS_NAME + 2];
    return bs_read_text(path, text, sizeof(text)) && bs_two_lines(text, a, b);
}
static void bs_picks_save(const char *path, const struct bs_pick *a, const struct bs_pick *b) {
    char text[2 * BS_NAME + 3];
    snprintf(text, sizeof(text), "%s\n%s\n", a->now, b->now);
    bs_write_text(path, text);
}
// The same in the options of the player: a name such as "models.txt". Needs ORB_HAS(option_write).
static bool bs_options_load(const char *name, struct bs_pick *a, struct bs_pick *b) {
    char text[2 * BS_NAME + 2];
    return orb->option_read(name, text, sizeof(text)) && bs_two_lines(text, a, b);
}
static void bs_options_save(const char *name, const struct bs_pick *a, const struct bs_pick *b) {
    char text[2 * BS_NAME + 3];
    snprintf(text, sizeof(text), "%s\n%s\n", a->now, b->now);
    orb->option_write(name, text);
}
#pragma clang diagnostic pop
