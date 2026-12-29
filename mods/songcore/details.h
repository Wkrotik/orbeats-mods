// The "songcore" part of a song's map-info.json, which OrBeats' app writes with SongCore's own Info.dat parser (app/core/song_details.h).
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"
#define JSON_NODES 8192  // Seven modes with five difficulties and nine colours each need 3000.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"  // Only a part of the text is read as JSON.
#include "orbeats_json.h"
#pragma clang diagnostic pop

enum { MODES = 8, DIFFS = 5, LABEL = 160, MOST_INFO = 2000001, COLORS = 9, LINES = 400, LETTERS = 48 << 10 };
enum line_kind { REQUIREMENT, SUGGESTION, WARNING, INFORMATION, PERSON };
struct details {
    char level[64];
    int modes;
    struct mode {
        char name[32], label[LABEL], icon[16];
        struct diff {
            char label[LABEL];
            signed char one_saber, lines;  // -1: the map says nothing.
            uint16_t first, count;         // Of its lines.
            uint16_t colors;               // Which ones it has.
            float color[COLORS][4];
        } diff[DIFFS];
    } mode[MODES];
    uint16_t all_people;                   // The first lines are about who made the map.
    int lines, letters;
    struct line { enum line_kind kind; const char *text, *more, *icon; } line[LINES];
    char letter[LETTERS];
};

static void copy_label(char *to, size_t size, struct json *from) {
    to[0] = 0;
    if (!from || from->type != 's') return;
    size_t n = strlen(from->str);
    if (n >= size) for (n = size - 1; n && ((unsigned char)from->str[n] & 0xC0) == 0x80; n--) {}  // Not in the middle of a character.
    memcpy(to, from->str, n), to[n] = 0;
}
static const char *kept(struct details *d, struct json *from) {
    if (!from || from->type != 's' || !from->str[0]) return "";
    const size_t n = strlen(from->str) + 1;
    if (n > LETTERS - (size_t)d->letters) return "";
    char *to = memcpy(d->letter + d->letters, from->str, n);
    d->letters += (int)n;
    return to;
}
static void add_line(struct details *d, enum line_kind kind, const char *text, const char *more, const char *icon) {
    if ((text[0] || more[0]) && d->lines < LINES) d->line[d->lines++] = (struct line){ kind, text, more, icon };
}
static bool own_icon(const char *name) {  // icon-0.png: only files that the app has put there.
    const size_t digits = !strncmp(name, "icon-", 5) ? strspn(name + 5, "0123456789") : 0;
    return digits >= 1 && digits <= 2 && !strcmp(name + 5 + digits, ".png");
}
static void read_colors(struct diff *to, struct json *from) {
    static const char *const names[COLORS] = { "colorLeft", "colorRight", "envColorLeft", "envColorRight", "envColorWhite", "envColorLeftBoost", "envColorRightBoost", "envColorWhiteBoost", "obstacleColor" };
    to->colors = 0;
    for (int i = 0; i < COLORS; i++) {
        struct json *c = json_get(from, names[i]);
        int n = 0;
        for (struct json *v = c && c->type == '[' ? c->child : NULL; v && n < 4 && v->type == 'n' && v->num >= 0 && v->num <= 100; v = v->next) to->color[i][n++] = (float)v->num;
        if (n == 4) to->colors |= (uint16_t)(1 << i);
    }
}
// In the text of a JSON string the second quote would have a backslash before it, so this finds only the real key.
static char *own_part(char *text) {
    static const char key[] = "\"songcore\":";
    char *at = strstr(text, key);
    return at ? at + sizeof(key) - 1 : NULL;
}
static void details_read(struct details *d, char *text) {
    static struct json_reader reader;
    static const char *const names[DIFFS] = { "Easy", "Normal", "Hard", "Expert", "ExpertPlus" };
    d->modes = d->lines = d->letters = d->all_people = 0;
    if (!(reader.at = own_part(text))) return;
    reader.used = reader.depth = 0;
    struct json *own = json_value(&reader), *modes = json_get(own, "characteristics"), *people = json_get(own, "contributors");
    for (struct json *p = people && people->type == '[' ? people->child : NULL; p; p = p->next) {
        const char *icon = kept(d, json_get(p, "icon"));
        add_line(d, PERSON, kept(d, json_get(p, "name")), kept(d, json_get(p, "role")), own_icon(icon) ? icon : "");
    }
    d->all_people = (uint16_t)d->lines;
    for (struct json *m = modes && modes->type == '{' ? modes->child : NULL; m && d->modes < MODES; m = m->next) {
        struct mode *to = &d->mode[d->modes];
        if (!m->key[0] || strlen(m->key) >= sizeof(to->name)) continue;
        strcpy(to->name, m->key);
        copy_label(to->label, sizeof(to->label), json_get(m, "label"));
        copy_label(to->icon, sizeof(to->icon), json_get(m, "icon"));
        if (!own_icon(to->icon)) to->icon[0] = 0;
        struct json *diffs = json_get(m, "difficulties");
        for (int i = 0; i < DIFFS; i++) {
            struct json *from = json_get(diffs, names[i]);
            copy_label(to->diff[i].label, sizeof(to->diff[i].label), json_get(from, "label"));
            to->diff[i].one_saber = (signed char)json_true(from, "oneSaber", -1);
            to->diff[i].lines = (signed char)json_true(from, "rotationLines", -1);
            read_colors(&to->diff[i], json_get(from, "colors"));
            static const char *const lists[] = { "requirements", "suggestions", "warnings", "information" };  // As in enum line_kind.
            to->diff[i].first = (uint16_t)d->lines;
            for (int k = REQUIREMENT; k <= INFORMATION; k++) {
                struct json *list = json_get(from, lists[k]);
                for (struct json *one = list && list->type == '[' ? list->child : NULL; one; one = one->next) add_line(d, (enum line_kind)k, kept(d, one), "", "");
            }
            to->diff[i].count = (uint16_t)(d->lines - to->diff[i].first);
        }
        d->modes++;
    }
}
static bool own_level(const char *level) {
    return strlen(level) == 37 && !strncmp(level, "bsd_additive_", 13) && strspn(level + 13, "0123456789abcdef") == 24;
}
// Of the level that was asked for last. NULL for the game's own songs; no modes when the map has nothing to say.
static const struct details *details_of(const char *level) {
    static struct details d;
    if (!own_level(level)) return NULL;
    if (!strcmp(d.level, level)) return &d;
    char path[160];
    void *room = NULL;
    snprintf(path, sizeof(path), ORB_HOME "/songs/%s-media/map-info.json", level);
    d.modes = d.lines = d.all_people = 0, strcpy(d.level, level);
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return &d;
    if (sceKernelMmap(0, MOST_INFO, 3, 0x1000 | 0x2, -1, 0, &room) >= 0) {
        char *text = room;
        size_t size = 0;
        int64_t n;
        while (size < MOST_INFO - 1 && (n = (int64_t)sceKernelRead(fd, text + size, MOST_INFO - 1 - size)) > 0) size += (size_t)n;
        text[size] = 0;
        if (size < MOST_INFO - 1) details_read(&d, text);
        sceKernelMunmap(room, MOST_INFO);
    }
    sceKernelClose(fd);
    return &d;
}
static const struct mode *mode_of(const struct details *d, const char *name) {
    for (int i = 0; d && i < d->modes; i++) if (!strcmp(d->mode[i].name, name)) return &d->mode[i];
    return NULL;
}
static const struct diff *diff_of(const struct details *d, const char *mode, int difficulty) {
    const struct mode *m = mode_of(d, mode);
    return m && difficulty >= 0 && difficulty < DIFFS ? &m->diff[difficulty] : NULL;
}
