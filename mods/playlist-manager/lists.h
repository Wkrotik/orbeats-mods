// The .bplist files: which songs they mean, and changing them. After PlaylistCore, src/Types/BPList.cpp and src/PlaylistCore.cpp: the fields and their
// meaning. A change only touches the `songs` of a file, as text, so whatever else somebody put into it stays. OrBeats on the PS4 uses the same files.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_songs.h"
#include "orbeats_panel.h"

enum { MOST_LISTS = 64, MOST_ROWS = 600, MOST_OTHERS = 256, MOST_FILE = 8 << 20, MOST_NAME = 200, MOST_TITLE = 132, LEVEL_NAME = 80 };
#define LIST_FILES ORB_HOME "/playlists"
static struct own_song { char level[LEVEL_ID + 1], hash[41], key[16]; } g_song[MOST_SONGS];
static int g_songs;
static char g_other[MOST_OTHERS][LEVEL_NAME];  // Level IDs of the game's own songs that are in a playlist.
static int g_others;
// row: the number of one of your songs, or -1 - the number of one of the others. missing: songs that are not on this PS4.
struct list { char file[MOST_NAME], title[MOST_TITLE]; int16_t row[MOST_ROWS]; int rows, missing; void *pack; uint32_t handle; struct picture cover; };
static struct list g_list[MOST_LISTS];
static int g_lists;
static _Atomic bool g_lists_read;  // Before that, only the thread uses all of this. After it, only the game's.

// ---- Parts of a JSON text. What is no JSON has no parts.
struct span { const char *at, *end; };
static const char *skip_space(const char *at) { while (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n') at++; return at; }
static const char *skip_string(const char *at) {  // From one quote to behind the other. NULL without one.
    for (at++; *at && *at != '"'; at++) if (*at == '\\' && !*++at) return NULL;
    return *at ? at + 1 : NULL;
}
static const char *skip_value(const char *at) {
    const char *const from = at;
    if (*at == '"') return skip_string(at);
    if (*at != '{' && *at != '[') {
        while (*at && !strchr(",]} \t\r\n", *at)) at++;
        const size_t n = (size_t)(at - from);
        const bool word = (n == 4 && (!memcmp(from, "true", 4) || !memcmp(from, "null", 4))) || (n == 5 && !memcmp(from, "false", 5));
        return word || (n && (*from == '-' || (*from >= '0' && *from <= '9'))) ? at : NULL;
    }
    for (int depth = 0; *at;) {
        if (*at == '"') { if (!(at = skip_string(at))) return NULL; continue; }
        if (*at == '{' || *at == '[') depth++;
        else if ((*at == '}' || *at == ']') && !--depth) return at + 1;
        at++;
    }
    return NULL;
}
// The next part of an object or array. *at: behind its bracket at first. name: NULL in an array.
static bool next_part(const char **at, struct span *name, struct span *value) {
    const char *p = skip_space(*at);
    if ((*at)[-1] != '[' && (*at)[-1] != '{') { if (*p != ',') return false; p = skip_space(p + 1); }
    if (name) {
        if (*p != '"' || !(name->end = skip_string(p))) return false;
        name->at = p, p = skip_space(name->end);
        if (*p++ != ':') return false;
        p = skip_space(p);
    }
    if (!*p || *p == ']' || *p == '}' || !(value->end = skip_value(p))) return false;
    return value->at = p, *at = value->end, true;
}
static struct span part_of(struct span object, const char *want) {
    struct span name, value;
    const size_t n = strlen(want);
    if (!object.at || *object.at != '{') return (struct span){ 0 };
    for (const char *at = object.at + 1; next_part(&at, &name, &value);) if ((size_t)(name.end - name.at) == n + 2 && !memcmp(name.at + 1, want, n)) return value;
    return (struct span){ 0 };
}
static struct span whole(const char *text) {
    if (!strncmp(text, "\xEF\xBB\xBF", 3)) text += 3;
    text = skip_space(text);
    const char *end = skip_value(text);
    return end ? (struct span){ text, end } : (struct span){ 0 };
}
// A text without its escapes, empty when it is none or too long.
static const char *text_in(struct span value, char *out, size_t room) {
    char raw[1024];
    const size_t n = (size_t)(value.end - value.at);
    out[0] = 0;
    if (!value.at || *value.at != '"' || n >= sizeof(raw)) return out;
    memcpy(raw, value.at, n), raw[n] = 0, g_json.at = raw;
    const char *text = json_string(&g_json);
    if (text && strlen(text) < room) strcpy(out, text);
    return out;
}

// ---- Files
struct file { char *text; size_t size, room; };
static bool make_room(struct file *f, size_t room) {
    void *at = NULL;
    *f = (struct file){ 0 };
    if (sceKernelMmap(0, room, 3, 0x1000 | 0x2, -1, 0, &at) < 0) return false;
    return f->text = at, f->room = room, true;
}
static void drop_file(struct file *f) { if (f->room) sceKernelMunmap(f->text, f->room); *f = (struct file){ 0 }; }
static void path_of(char out[MOST_NAME + 40], const char *file, const char *ending) { snprintf(out, MOST_NAME + 40, LIST_FILES "/%s%s", file, ending); }
static bool load_file(const char *name, struct file *f) {  // With a 0 behind it.
    char path[MOST_NAME + 40];
    int64_t n = 0;
    path_of(path, name, "");
    *f = (struct file){ 0 };
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    const int64_t size = sceKernelLseek(fd, 0, 2);
    if (size > 0 && size <= MOST_FILE && sceKernelLseek(fd, 0, 0) == 0 && make_room(f, (size_t)size + 1))
        while (f->size < (size_t)size && (n = (int64_t)sceKernelRead(fd, f->text + f->size, (size_t)size - f->size)) > 0) f->size += (size_t)n;
    sceKernelClose(fd);
    if (f->room && f->size == (size_t)size) return f->text[size] = 0, true;
    return drop_file(f), false;
}
static bool save_file(const char *name, const struct file *f) {  // The old one stays until the new one is complete.
    char path[MOST_NAME + 40], fresh[MOST_NAME + 40];
    path_of(path, name, ""), path_of(fresh, name, ".new");
    const int fd = bs_create(fresh);
    size_t done = 0;
    int64_t n = 0;
    if (fd < 0) return false;
    while (done < f->size && (n = (int64_t)sceKernelWrite(fd, f->text + done, f->size - done)) > 0) done += (size_t)n;
    const bool closed = sceKernelClose(fd) >= 0;
    if (done == f->size && closed && sceKernelRename(fresh, path) >= 0) return true;
    sceKernelUnlink(fresh);
    return false;
}
static void add_text(struct file *f, const char *text, size_t n) { if (f->size + n < f->room) memcpy(f->text + f->size, text, n), f->size += n; }
static void add_string(struct file *f, const char *text) {  // With quotes and escapes.
    add_text(f, "\"", 1);
    for (; *text; text++) {
        char code[8];
        if ((unsigned char)*text < 32) add_text(f, code, (size_t)snprintf(code, sizeof(code), "\\u%04x", (unsigned)*text));
        else { if (*text == '"' || *text == '\\') add_text(f, "\\", 1); add_text(f, text, 1); }
    }
    add_text(f, "\"", 1);
}

// ---- What a file says
static void make_lower(char *s) { for (; *s; s++) if (*s >= 'A' && *s <= 'Z') *s += 32; }
static int other_song(const char *id) {  // Its number, or -1 when there is no more room.
    for (int i = 0; i < g_others; i++) if (!strcmp(g_other[i], id)) return i;
    if (g_others == MOST_OTHERS) return -1;
    return strcpy(g_other[g_others], id), g_others++;
}
enum { MISSING = 10000, NO_SONG };
static int song_in(struct span row) {  // As in struct list, or one of the above.
    char id[256], hash[64], key[32];
    text_in(part_of(row, "levelid"), id, sizeof(id)), text_in(part_of(row, "hash"), hash, sizeof(hash)), text_in(part_of(row, "key"), key, sizeof(key));
    const bool custom = !strncmp(id, "custom_level_", 13) || !strncmp(id, "custom_levelpack_", 17);
    if (custom && !hash[0]) snprintf(hash, sizeof(hash), "%.63s", strrchr(id, '_') + 1);
    make_lower(hash), make_lower(key);
    if (hash[0]) for (int i = 0; i < g_songs; i++) if (!strcmp(g_song[i].hash, hash)) return i;
    if (id[0]) for (int i = 0; i < g_songs; i++) if (!strcmp(g_song[i].level, id)) return i;
    if (key[0]) for (int i = 0; i < g_songs; i++) if (!strcmp(g_song[i].key, key)) return i;
    if (!hash[0] && !key[0] && !id[0]) return NO_SONG;
    if (hash[0] || key[0] || !strncmp(id, "bsd_additive_", 13) || strlen(id) >= LEVEL_NAME) return MISSING;
    const int other = other_song(id);
    return other < 0 ? MISSING : -1 - other;
}
static bool has_song(const struct list *l, int song) { for (int i = 0; i < l->rows; i++) if (l->row[i] == song) return true; return false; }
static bool read_list(struct list *l, const char *text) {
    const struct span all = whole(text), songs = part_of(all, "songs");
    char title[MOST_TITLE];
    if (!songs.at || *songs.at != '[') return false;
    text_in(part_of(all, "playlistTitle"), title, sizeof(title));
    size_t n = 0;
    for (const char *s = title; *s; s++) if ((unsigned char)*s >= 32 && (n || *s != ' ')) l->title[n++] = *s;
    while (n && l->title[n - 1] == ' ') n--;
    l->title[n] = 0, l->rows = l->missing = 0;
    struct span row;
    for (const char *at = songs.at + 1; next_part(&at, NULL, &row);) {
        const int song = song_in(row);
        if (song == MISSING) l->missing++;
        else if (song != NO_SONG && l->rows < MOST_ROWS && !has_song(l, song)) l->row[l->rows++] = (int16_t)song;
    }
    return n > 0;
}
static int by_file(const void *a, const void *b) {  // The same order as in the app.
    const char *x = ((const struct list *)a)->file, *y = ((const struct list *)b)->file;
    const int r = strcasecmp(x, y);
    return r ? r : strcmp(x, y);
}

// ---- Covers. They are large, so the thread has one at a time ready, and the game makes a picture of it when it draws its next frame.
static struct { _Atomic bool full; char file[MOST_NAME]; struct file bytes; } g_cover;
static bool read_cover(const char *text, size_t size, struct file *out) {
    const struct span all = whole(text);
    struct span image = part_of(all, "image");
    if (!image.at || image.end - image.at < 32) image = part_of(all, "imageString");
    if (!image.at || *image.at != '"' || image.end - image.at < 32 || !make_room(out, size)) return false;
    const char *at = image.at + 1, *comma = memchr(at, ',', 64 < image.end - at ? 64 : (size_t)(image.end - at));
    unsigned bits = 0;
    int have = 0;
    for (at = comma ? comma + 1 : at; at < image.end - 1; at++) {
        const char c = *at;
        const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (v < 0) continue;  // Also the \ in front of a /.
        bits = bits << 6 | (unsigned)v, have += 6;
        if (have >= 8) have -= 8, out->text[out->size++] = (char)(bits >> have);
    }
    return true;
}
static bool size_of_image(const uint8_t *b, size_t n, uint32_t *wide, uint32_t *high) {  // Of a PNG or JPEG.
    if (n > 24 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8)) return *wide = big_endian(b + 16), *high = big_endian(b + 20), true;
    if (n < 4 || b[0] != 0xFF || b[1] != 0xD8) return false;
    for (size_t at = 2; at + 9 < n && b[at] == 0xFF; at += 2 + (size_t)(b[at + 2] << 8 | b[at + 3]))
        if (b[at + 1] >= 0xC0 && b[at + 1] <= 0xCF && b[at + 1] != 0xC4 && b[at + 1] != 0xC8 && b[at + 1] != 0xCC)
            return *high = (uint32_t)(b[at + 5] << 8 | b[at + 6]), *wide = (uint32_t)(b[at + 7] << 8 | b[at + 8]), true;
    return false;
}

// ---- The thread
static void read_song(int i, const char *level, struct json *info, int64_t written) {
    (void)written;
    struct own_song *to = &g_song[i];
    struct json *key = json_get(info, "id"), *versions = json_get(info, "versions"), *hash = versions && versions->type == '[' ? json_get(versions->child, "hash") : NULL;
    strcpy(to->level, level);
    if (key && key->type == 's' && strlen(key->str) < sizeof(to->key)) strcpy(to->key, key->str), make_lower(to->key);
    if (hash && hash->type == 's' && strlen(hash->str) == 40) strcpy(to->hash, hash->str), make_lower(to->hash);
}
static void list_files(void) {
    static char names[4096];
    const int fd = sceKernelOpen(LIST_FILES, 0x20000, 0);
    int got;
    while (fd >= 0 && (got = sceKernelGetdents(fd, names, sizeof(names))) > 0)
        for (int at = 0; at + 8 < got;) {
            const int step = *(uint16_t *)(names + at + 4), length = *(uint8_t *)(names + at + 7);
            const char *name = names + at + 8;
            at += step ? step : got;
            if (length < 8 || length >= MOST_NAME || name[0] == '.' || strncasecmp(name + length - 7, ".bplist", 7) || g_lists == MOST_LISTS) continue;
            memcpy(g_list[g_lists].file, name, (size_t)length), g_list[g_lists++].file[length] = 0;
        }
    if (fd >= 0) sceKernelClose(fd);
    qsort(g_list, (size_t)g_lists, sizeof(*g_list), by_file);
}
static bool known_song(const char *level) { for (int i = 0; i < g_songs; i++) if (!strcmp(g_song[i].level, level)) return true; return false; }
// On the game's thread, before the packs are shown. A song that came while the game runs can be one that a playlist has been missing.
static void read_new_songs(void) {
    if (!g_lists_read || !songs_came()) return;
    const int before = g_songs;
    g_songs = each_new_song(g_songs, known_song, read_song);
    for (int i = 0; i < g_lists && g_songs > before; i++) {
        struct file f;
        if (g_list[i].missing && load_file(g_list[i].file, &f)) read_list(&g_list[i], f.text), drop_file(&f);
    }
}
static void *read_all(void *waits) {
    static char files[MOST_LISTS][MOST_NAME];
    struct file f;
    int kept = 0;
    g_songs = each_song(read_song);
    list_files();
    for (int i = 0; i < g_lists; i++) {
        if (load_file(g_list[i].file, &f) && read_list(&g_list[i], f.text)) {
            if (kept != i) g_list[kept] = g_list[i];
            strcpy(files[kept++], g_list[i].file);
        } else bs_log("%s is not a playlist", g_list[i].file);
        drop_file(&f);
    }
    const int count = g_lists = kept;
    g_lists_read = true;
    for (int i = 0; i < count && waits; i++) {
        struct file image = { 0 };
        if (load_file(files[i], &f) && read_cover(f.text, f.size, &image)) {
            while (g_cover.full) sceKernelUsleep(5000);
            strcpy(g_cover.file, files[i]), g_cover.bytes = image, g_cover.full = true;
        }
        drop_file(&f);
    }
    return NULL;
}

// ---- Changes. Afterwards the list is as its file, which is read again first: the file counts, not what was known about it.
static bool change_list(struct list *l, int song, bool add, const char *title) {
    struct file old, new;
    if (!load_file(l->file, &old)) return false;
    const struct span all = whole(old.text), songs = part_of(all, "songs");
    bool ok = songs.at && *songs.at == '[' && make_room(&new, old.size + 2048);
    if (ok) {
        bool any = false, there = false;
        struct span row;
        const char *at = songs.at + 1;
        add_text(&new, old.text, (size_t)(at - old.text));
        while (next_part(&at, NULL, &row)) {
            const bool same = song_in(row) == song;
            there |= same;
            if (same && !add) continue;
            if (any) add_text(&new, ",", 1);
            add_text(&new, row.at, (size_t)(row.end - row.at)), any = true;
        }
        ok = *skip_space(at) == ']' || (*skip_space(at) == ',' && *skip_space(skip_space(at) + 1) == ']');  // Damaged behind the last song that could be read: leave it alone.
        if (add && !there) {
            const struct own_song *own = song >= 0 ? &g_song[song] : NULL;
            char id[LEVEL_NAME];
            snprintf(id, sizeof(id), "%s%s", own && own->hash[0] ? "custom_level_" : "", !own ? g_other[-1 - song] : own->hash[0] ? own->hash : own->level);
            add_text(&new, any ? ",{" : "{", any ? 2 : 1);
            if (own && own->key[0]) add_text(&new, "\"key\":", 6), add_string(&new, own->key), add_text(&new, ",", 1);
            if (own && own->hash[0]) add_text(&new, "\"hash\":", 7), add_string(&new, own->hash), add_text(&new, ",", 1);
            add_text(&new, "\"levelid\":", 10), add_string(&new, id), add_text(&new, ",\"songName\":", 12), add_string(&new, title), add_text(&new, "}", 1);
        }
        add_text(&new, "]", 1), add_text(&new, songs.end, old.size - (size_t)(songs.end - old.text));
        ok = ok && new.size + 1 < new.room && save_file(l->file, &new);
        if (ok) new.text[new.size] = 0, read_list(l, new.text);
        drop_file(&new);
    }
    drop_file(&old);
    return ok;
}
// What the app allows: no more than 40 letters, and nothing around them. Empty when nothing is left.
static void clean_title(char out[MOST_TITLE], const char *typed) {
    size_t n = 0;
    for (int letters = 0; *typed; typed++) {
        const unsigned char c = (unsigned char)*typed;
        if (c < 32 || c == 127 || (c == ' ' && !n)) continue;
        if ((c & 0xC0) != 0x80 && (++letters > 40 || n + 4 > 128)) break;
        out[n++] = (char)c;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}
// Only its title: the file keeps its name. OrBeats paints the name into the pictures it makes itself, so such a one goes, and OrBeats makes a new one.
static bool rename_list(struct list *l, const char *title) {
    struct file old, new;
    if (!load_file(l->file, &old)) return false;
    const struct span all = whole(old.text), was = part_of(all, "playlistTitle"), mark = part_of(part_of(all, "customData"), "orbeatsCover"), none = { 0 };
    const bool painted = mark.at && *mark.at == '"' && mark.end - mark.at > 2;
    struct span change[4] = { was, painted ? mark : none, painted ? part_of(all, "image") : none, painted ? part_of(all, "imageString") : none };
    bool ok = was.at && *was.at == '"' && make_room(&new, old.size + 2 * MOST_TITLE + 16);
    if (ok) {
        const char *at = old.text;
        for (;;) {  // One after the other, as they come in the file.
            struct span *next = NULL;
            for (int i = 0; i < 4; i++) if (change[i].at && (!next || change[i].at < next->at)) next = &change[i];
            if (!next) break;
            add_text(&new, at, (size_t)(next->at - at)), add_string(&new, next->at == was.at ? title : ""), at = next->end, next->at = NULL;
        }
        add_text(&new, at, old.size - (size_t)(at - old.text));
        ok = new.size + 1 < new.room && save_file(l->file, &new);
        if (ok) new.text[new.size] = 0, read_list(l, new.text);
        if (ok && painted) {
            static struct picture last;  // The game may still show it until the packs are made again.
            forget_picture(&last), last = l->cover, l->cover = (struct picture){ 0 };
        }
        drop_file(&new);
    }
    drop_file(&old);
    return ok;
}
static struct list *list_with(const char *file) { for (int i = 0; i < g_lists; i++) if (!strcmp(g_list[i].file, file)) return &g_list[i]; return NULL; }
static struct list *new_list(void) {  // "Playlist 1" and so on, until it gets another name.
    struct list made = { 0 };
    char path[MOST_NAME + 40], text[160];
    if (g_lists == MOST_LISTS) return NULL;
    for (int i = 1, fd = 0; fd >= 0; i++) {
        snprintf(made.title, MOST_TITLE, "Playlist %d", i), snprintf(made.file, MOST_NAME, "Playlist %d.bplist", i);
        for (int k = 0; k < g_lists; k++) if (!strcmp(g_list[k].title, made.title)) { made.file[0] = 0; break; }
        if (!made.file[0]) continue;
        path_of(path, made.file, ""), fd = sceKernelOpen(path, 0, 0);
        if (fd >= 0) sceKernelClose(fd);
    }
    bs_folder(LIST_FILES);
    struct file f = { text, (size_t)snprintf(text, sizeof(text), "{\"playlistTitle\":\"%s\",\"playlistAuthor\":\"OrBeats\",\"songs\":[]}", made.title), 0 };
    if (!save_file(made.file, &f)) return NULL;
    g_list[g_lists++] = made;
    qsort(g_list, (size_t)g_lists, sizeof(*g_list), by_file);
    return list_with(made.file);
}
static bool delete_list(struct list *l) {
    char path[MOST_NAME + 40];
    path_of(path, l->file, "");
    if (sceKernelUnlink(path) < 0) return false;
    if (l->handle) il2cpp_gchandle_free(l->handle);
    forget_picture(&l->cover);
    const size_t at = (size_t)(l - g_list);
    memmove(l, l + 1, ((size_t)--g_lists - at) * sizeof(*l));
    return true;
}
