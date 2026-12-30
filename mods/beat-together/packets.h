// The messages of MultiplayerCore, with which modded players tell each other about custom songs. They are parts of the game's own packets, so players
// and servers without the mod skip them. Nothing here touches the game.
//
//     packet:  sender, receiver, options, then parts until the end
//     part:    length (7 bits per byte), 7 for "session", 100 for MultiplayerCore, name of the message, its content
//
// Numbers have their lowest byte first, a string is its length in bytes (4) and UTF-8.
// From MultiplayerCore for Quest (EnderdracheLP/MultiplayerCore.Quest ead38e4, MIT, LICENSE.upstream): MpPacketSerializer, MpBeatmapPacket, MpPlayerData.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { TO_ALL = 127, ENCRYPTED = 1, SESSION = 7, CORE = 100, HASH = 40, PART = 3000, STYLES = 5, NEEDS = 6, PEOPLE = 12 };
#define CUSTOM "custom_level_"

struct out { uint8_t *at; size_t n, room; bool full; };
static void put(struct out *o, const void *from, size_t n) {
    if (n > o->room - o->n) o->full = true;
    if (o->full) return;
    memcpy(o->at + o->n, from, n), o->n += n;
}
static void put_byte(struct out *o, unsigned v) { const uint8_t b = (uint8_t)v; put(o, &b, 1); }
static void put_int(struct out *o, uint32_t v) { put(o, &v, 4); }
static void put_float(struct out *o, float v) { put(o, &v, 4); }
static void put_text(struct out *o, const char *s) { put_int(o, (uint32_t)strlen(s)), put(o, s, strlen(s)); }

struct in { const uint8_t *at, *end; bool bad; };
static const uint8_t *get(struct in *i, size_t n) {
    if (i->bad || n > (size_t)(i->end - i->at)) return i->bad = true, NULL;
    return i->at += n, i->at - n;
}
static int get_byte(struct in *i) { const uint8_t *p = get(i, 1); return p ? *p : 0; }
static uint32_t get_int(struct in *i) { uint32_t v = 0; const uint8_t *p = get(i, 4); return p ? memcpy(&v, p, 4), v : 0; }
static float get_float(struct in *i) { float v = 0; const uint8_t *p = get(i, 4); return p ? memcpy(&v, p, 4), v : 0; }
static uint32_t get_size(struct in *i) {
    uint32_t v = 0;
    for (int shift = 0; shift < 32; shift += 7) {
        const uint8_t *p = get(i, 1);
        if (!p) return 0;
        v |= (uint32_t)(*p & 127) << shift;
        if (*p < 128) return v;
    }
    return i->bad = true, 0;
}
static int64_t get_long(struct in *i) {  // 7 bits per byte, like a length.
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
        const uint8_t *p = get(i, 1);
        if (!p) return 0;
        v |= (uint64_t)(*p & 127) << shift;
        if (*p < 128) return (int64_t)v;
    }
    return i->bad = true, 0;
}
// For a menu: cut to the room, without tags, control characters and broken UTF-8.
static void get_text(struct in *i, char *out, size_t room) {
    const uint32_t n = get_int(i);
    const uint8_t *s = get(i, n);
    size_t at = 0;
    for (uint32_t k = 0; s && k < n;) {
        const uint8_t c = s[k];
        const unsigned more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 9;
        bool good = more < 4 && k + more < n;
        for (unsigned m = 1; good && m <= more; m++) good = (s[k + m] & 0xC0) == 0x80;
        if (good && ((c == 0xE0 && s[k + 1] < 0xA0) || (c == 0xED && s[k + 1] > 0x9F) || (c == 0xF0 && s[k + 1] < 0x90) || (c == 0xF4 && s[k + 1] > 0x8F))) good = false;
        if (!good || c < 32 || c == 127 || c == '<' || c == '>') { k++; continue; }
        if (at + more + 1 >= room) break;
        memcpy(out + at, s + k, more + 1), at += more + 1, k += more + 1;
    }
    out[at] = 0;
}

// ---- Song hashes: 40 digits, large letters as in the IDs that SongCore makes.
static bool hash_copy(char out[HASH + 1], const char *from) {
    for (int i = 0; i < HASH; i++) {
        const char c = from[i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))) return out[0] = 0, false;
        out[i] = c >= 'a' ? (char)(c - 32) : c;
    }
    return out[HASH] = 0, true;
}
static bool hash_of_id(char out[HASH + 1], const char *level) {
    return out[0] = 0, !strncmp(level, CUSTOM, sizeof(CUSTOM) - 1) && hash_copy(out, level + sizeof(CUSTOM) - 1);
}

// ---- A song that somebody has picked
struct picked {
    char hash[HASH + 1], name[128], sub[96], artist[96], mapper[96], mode[48];
    float bpm, duration;
    uint32_t difficulty;
    unsigned needs_mods;  // Of a song that was read: a bit for each difficulty that asks for a mod, other than Chroma.
    int styles, people;
    struct { uint8_t difficulty; int needs; const char *need[NEEDS]; } style[STYLES];  // Every difficulty of this mode, and what each one requires.
    struct { const char *role, *name; } person[PEOPLE];
};
static void part_begin(struct out *o, const char *message) { put_byte(o, SESSION), put_byte(o, CORE), put_text(o, message); }
static void write_picked(struct out *o, const struct picked *p) {
    part_begin(o, "MpBeatmapPacket");
    put_text(o, p->hash), put_text(o, p->name), put_text(o, p->sub), put_text(o, p->artist), put_text(o, p->mapper);
    put_float(o, p->bpm), put_float(o, p->duration), put_text(o, p->mode), put_int(o, p->difficulty);
    put_byte(o, (unsigned)p->styles);
    for (int i = 0; i < p->styles; i++) {
        put_byte(o, p->style[i].difficulty), put_byte(o, (unsigned)p->style[i].needs);
        for (int k = 0; k < p->style[i].needs; k++) put_text(o, p->style[i].need[k]);
    }
    put_byte(o, (unsigned)p->people);
    for (int i = 0; i < p->people; i++) put_text(o, p->person[i].role), put_text(o, p->person[i].name), put_text(o, "");
    put_byte(o, 0);  // The colours of the map: nobody needs them for a song that they have themselves.
}
static bool read_picked(struct in *i, struct picked *p) {  // Only what can be shown.
    char hash[64];
    memset(p, 0, sizeof(*p));
    get_text(i, hash, sizeof(hash)), get_text(i, p->name, sizeof(p->name)), get_text(i, p->sub, sizeof(p->sub)), get_text(i, p->artist, sizeof(p->artist));
    get_text(i, p->mapper, sizeof(p->mapper)), p->bpm = get_float(i), p->duration = get_float(i), get_text(i, p->mode, sizeof(p->mode)), p->difficulty = get_int(i);
    if (!(p->bpm > 0 && p->bpm < 10000)) p->bpm = 0;
    if (!(p->duration > 0 && p->duration < 100000)) p->duration = 0;
    if (i->bad) return false;
    struct in more = *i;  // What follows is not needed to show the song, so it may be damaged.
    for (int k = get_byte(&more); k > 0 && !more.bad; k--) {
        const int difficulty = get_byte(&more);
        for (int n = get_byte(&more); n > 0 && !more.bad; n--) {
            char need[32];
            get_text(&more, need, sizeof(need));
            if (!more.bad && difficulty < 8 && need[0] && strcmp(need, "Chroma")) p->needs_mods |= 1u << difficulty;
        }
    }
    return strlen(hash) == HASH && hash_copy(p->hash, hash);
}
// Who plays: no name and no number of the player, only the console and the version.
static void write_player(struct out *o, const char *version) { part_begin(o, "MpPlayerData"), put_text(o, ""), put_int(o, 4), put_text(o, version); }

// ---- Packets
static void add_part(struct out *packet, const struct out *part) {
    if (part->full || !part->n) return;
    const size_t before = packet->n;
    for (size_t n = part->n;; n >>= 7) { put_byte(packet, (n & 127) | (n > 127 ? 128 : 0)); if (n < 128) break; }
    put(packet, part->at, part->n);
    if (packet->full) packet->n = before, packet->full = false;  // Whole parts only.
}
static void each_message(const uint8_t *data, size_t size, void (*use)(const char *message, struct in *content, bool server)) {
    struct in packet = { data, data + size, false };
    const uint8_t *head = get(&packet, 3);
    if (!head || head[2] & ENCRYPTED) return;
    while (packet.at < packet.end) {
        const uint32_t n = get_size(&packet);
        const uint8_t *p = get(&packet, n);
        if (!p) return;
        if (n < 2 || p[0] != SESSION || p[1] != CORE) continue;
        struct in part = { p + 2, p + n, false };
        char message[64];
        get_text(&part, message, sizeof(message));
        if (!part.bad) use(message, &part, !head[0]);  // The room itself is number 0.
    }
}

// ---- The address of a server, as in the settings of BeatTogether: {"ApiUrl": "http://...", "StatusUri": "http://...", "MaxPartySize": 20, "DisableSsl": true}
struct server { char api[160], status[160]; int most; bool plain; };
static bool good_url(const char *s) {
    if (!s || strlen(s) >= 160 || (strncmp(s, "http://", 7) && strncmp(s, "https://", 8)) || strlen(strstr(s, "//") + 2) < 3) return false;
    for (; *s; s++) if (*s < 33 || *s > 126) return false;
    return true;
}
