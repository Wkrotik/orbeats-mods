// The files of HitScoreVisualizer, and what they say about a cut. After HitScoreVisualizer for PC by Eris and contributors (MIT, LICENSE.upstream),
// 3ef7c064fac9adafc78500fa7a5353d03336157c: Models/HsvConfigModel.cs, Models/ConfigMigrations, Utilities/Extensions/ScoreJudgment.cs, JudgmentExtensions.cs and
// DirectionConversion.cs. The Quest port has no license, so nothing is taken from there.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <math.h>
#include <stdio.h>
#include "orbeats_json.h"

enum { MOST_JUDGMENTS = 120, NORMAL = 0, HEAD, LINK, BEFORE = LINK, CENTER, AFTER, TIME, LISTS };  // Lists of judgments. Chain links have a single one of their own.
enum display { TEXT_THEN_SCORE, FORMAT, TEXT_ONLY, NUMERIC, SCORE_ON_TOP, DIRECTIONS };
struct judgment { double threshold; const char *text; float color[4]; bool fade; };
enum { MISS = 0, WRONG_DIRECTION, WRONG_COLOR, BOMB, FAILS, MOST_FAILS = 64 };  // Texts instead of the game's signs.
struct fail { const char *text; float color[4]; };
struct hsv {
    enum display display;
    bool updates, full_swing;             // Whether the text changes while the saber still moves; assume the best swing until then.
    bool has_place, has_offset;
    float place[3], offset[3];
    int decimals, shift;                  // Of the time dependence.
    struct judgment link;
    struct { struct judgment *at; int count; } list[LISTS];
    struct judgment all[MOST_JUDGMENTS];  // The text is in the file's own buffer.
    int used;
    struct { struct fail at[MOST_FAILS]; int count, next; bool random; } fail[FAILS];
};
struct cut { int before, center, after, total, most, kind; float normal[3], from[3]; };  // from: to the middle of the note, from where it was cut.

static void hsv_color(float out[4], struct json *from) {
    int n = 0;
    float c[4];
    for (struct json *v = from && from->type == '[' ? from->child : NULL; v && n < 4; v = v->next) {
        if (v->type != 'n' || !(fabs(v->num) <= 100)) break;
        c[n++] = (float)v->num;
    }
    for (int i = 0; i < 4; i++) out[i] = n == 4 ? c[i] : 0;
}
static bool hsv_place(float out[3], struct json *from) {
    static const char *const axis[] = { "x", "y", "z" };
    if (!from || from->type != '{') return false;
    for (int i = 0; i < 3; i++) out[i] = (float)json_num(from, axis[i], 0);
    return fabsf(out[0]) <= 1000 && fabsf(out[1]) <= 1000 && fabsf(out[2]) <= 1000;
}
static const char *hsv_text(struct json *from, const char *other) {
    struct json *t = json_get(from, "text");
    return t && t->type == 's' ? t->str : other;
}
static bool hsv_list(struct hsv *c, int which, struct json *from) {  // The highest threshold first. False when there are too many.
    c->list[which].at = c->all + c->used;
    for (struct json *one = from && from->type == '[' ? from->child : NULL; one; one = one->next) {
        if (one->type != '{') continue;
        if (c->used == MOST_JUDGMENTS) return false;
        struct judgment j = { json_num(one, "threshold", 0), hsv_text(one, ""), { 0 }, json_true(one, "fade", false) };
        hsv_color(j.color, json_get(one, "color"));
        int i = c->list[which].count++;
        for (; i && c->list[which].at[i - 1].threshold < j.threshold; i--) c->list[which].at[i] = c->list[which].at[i - 1];
        c->list[which].at[i] = j, c->used++;
    }
    return true;
}
static void hsv_only(struct hsv *c, int which, const char *text) {
    if (c->used == MOST_JUDGMENTS) return;
    c->list[which].at = c->all + c->used, c->list[which].count = 1;
    c->all[c->used++] = (struct judgment){ 0, text, { 1, 1, 1, 1 }, false };
}
static void hsv_fails(struct hsv *c, struct json *root) {
    static const char *const types[] = { "All", "WrongDirection", "WrongColor", "Bomb" };
    struct json *misses = json_get(root, "missDisplays"), *cuts = json_get(root, "badCutDisplays");
    for (int i = 0; i < FAILS; i++) {
        c->fail[i].random = json_true(root, i == MISS ? "randomizeMissDisplays" : "randomizeBadCutDisplays", true);
        struct json *list = i == MISS ? misses : cuts;
        for (struct json *one = list && list->type == '[' ? list->child : NULL; one && c->fail[i].count < MOST_FAILS; one = one->next) {
            struct json *type = json_get(one, "type");
            int kind = 0;
            if (one->type != '{') continue;
            for (int k = 0; type && k <= BOMB; k++) if (type->type == 's' ? !strcasecmp(type->str, types[k]) : type->type == 'n' && type->num == k) kind = k;
            if (i != MISS && kind && kind != i) continue;
            struct fail *f = &c->fail[i].at[c->fail[i].count++];
            f->text = hsv_text(one, "");
            hsv_color(f->color, json_get(one, "color"));
        }
    }
}
static const struct fail *hsv_fail(struct hsv *c, int kind, uint32_t random) {  // The next text, or NULL for the game's own sign.
    const int n = c->fail[kind].count;
    if (!n) return NULL;
    if (c->fail[kind].random) return &c->fail[kind].at[random % (uint32_t)n];
    const int now = c->fail[kind].next;
    return c->fail[kind].next = (now + 1) % n, &c->fail[kind].at[now];
}
// Why a file cannot be used, or NULL. Keeps pointers into `text`.
static const char *hsv_load(struct hsv *c, struct json_reader *reader, char *text) {
    memset(c, 0, sizeof(*c));
    struct json *root = json_parse(reader, text);
    if (!root || root->type != '{') return "not a file of HitScoreVisualizer";
    const double version = json_num(root, "majorVersion", 0) * 10000 + json_num(root, "minorVersion", 0) * 100 + json_num(root, "patchVersion", 0);
    if (!(version >= 20000)) return "made for a version before 2.0.0";
    static const char *const displays[] = { "none", "format", "textOnly", "numeric", "scoreOnTop", "directions" }, *const lists[] = { "judgments", "chainHeadJudgments", "beforeCutAngleJudgments", "accuracyJudgments", "afterCutAngleJudgments", "timeDependenceJudgments" };
    struct json *mode = json_get(root, "displayMode"), *link = json_get(root, "chainLinkDisplay");
    for (int i = 0; mode && i < 6; i++) if (mode->type == 's' ? !strcasecmp(mode->str, displays[i]) : mode->type == 'n' && mode->num == i) c->display = (enum display)i;
    c->updates = version <= 20203 || json_true(root, "doIntermediateUpdates", true), c->full_swing = json_true(root, "assumeMaxPostSwing", false);
    c->has_offset = hsv_place(c->offset, json_get(root, "targetPositionOffset"));
    c->has_place = hsv_place(c->place, json_get(root, "fixedPosition"));
    if (version <= 30200 && json_true(root, "useFixedPos", false)) {
        c->has_place = true, c->place[0] = (float)json_num(root, "fixedPosX", 0), c->place[1] = (float)json_num(root, "fixedPosY", 0), c->place[2] = (float)json_num(root, "fixedPosZ", 0);
        for (int i = 0; i < 3; i++) if (!(fabsf(c->place[i]) <= 1000)) return "its place is too far away";
    }
    const double decimals = json_num(root, "timeDependenceDecimalPrecision", 1), shift = json_num(root, "timeDependenceDecimalOffset", 2);
    if (!(decimals >= 0 && decimals <= 99 && shift >= 0 && shift <= 38)) return "impossible decimals";
    c->decimals = decimals > 9 ? 9 : (int)decimals, c->shift = (int)shift;
    for (int i = 0; i < LISTS; i++) if (!hsv_list(c, i, json_get(root, lists[i]))) return "too many judgments";
    // What the original changes in files of older versions.
    if (version <= 20000) for (int i = BEFORE; i <= AFTER; i++) hsv_only(c, i, "%s");
    if (version <= 20100) {  // The best score was 110. (The original also drops every other judgment here, which looks like a mistake.)
        for (int i = 0; i < c->list[NORMAL].count; i++) if (c->list[NORMAL].at[i].threshold == 110) c->list[NORMAL].at[i].threshold = 115;
        for (int i = 0; i < c->list[CENTER].count; i++) if (c->list[CENTER].at[i].threshold == 10) c->list[CENTER].at[i].threshold = 15;
    }
    if (!c->list[HEAD].count) hsv_only(c, HEAD, "%s");
    for (int k = NORMAL; k < LISTS; k++) {
        if (k <= HEAD && !c->list[k].count) return "no judgments";
        if (k <= HEAD && c->list[k].at[0].fade) return "the first judgment cannot fade";
        for (int i = 1; i < c->list[k].count; i++) if (c->list[k].at[i - 1].threshold == c->list[k].at[i].threshold) return "two judgments for the same score";
    }
    hsv_fails(c, root);
    c->link = (struct judgment){ 0, "<u>20</u>", { 1, 1, 1, 1 }, false };
    if (link && link->type == '{') c->link.text = hsv_text(link, ""), hsv_color(c->link.color, json_get(link, "color"));
    return NULL;
}

struct hsv_out { char *at, *end; };
__attribute__((format(printf, 2, 3))) static void put_text(struct hsv_out *o, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    const int n = vsnprintf(o->at, (size_t)(o->end - o->at), format, ap);
    va_end(ap);
    if (n > 0) o->at += n < o->end - o->at ? n : o->end - o->at - 1;
}
static const char *hsv_arrow(const struct cut *cut) {  // Where the cut was too far, from the middle of the note.
    static const struct { float x, y; const char *there, *opposite; } way[] = {
        { 0, -1, "↓", "↑" }, { -0.70710678f, -0.70710678f, "↙", "↗" }, { -1, 0, "←", "→" }, { -0.70710678f, 0.70710678f, "↖", "↘" } };
    int best = -1;
    float most = -1;
    for (int i = 0; i < 4; i++) {
        const float along = fabsf(cut->normal[0] * way[i].x + cut->normal[1] * way[i].y);
        if (along > most) most = along, best = i;
    }
    return best < 0 ? "" : way[best].x * cut->from[0] + way[best].y * cut->from[1] > 0 ? way[best].there : way[best].opposite;
}
static const char *hsv_segment(const struct hsv *c, int list, double score) {
    for (int i = 0; i < c->list[list].count; i++) if (score >= c->list[list].at[i].threshold) return c->list[list].at[i].text;
    return "";
}
static void hsv_format(const struct hsv *c, struct hsv_out *o, const char *text, const struct cut *cut, bool inner) {  // inner: the text of a time judgment, which knows fewer signs.
    const double depth = fabs((double)cut->normal[2]);
    for (; *text; text++) {
        const char *next = strchr(text, '%');
        const size_t plain = next ? (size_t)(next - text) : strlen(text);
        put_text(o, "%.*s", (int)plain, text);
        if (!next) return;
        text = next + 1;
        switch (inner && *text && !strchr("t%n", *text) ? 'x' : *text) {
        case 0: put_text(o, "%% "); return;
        case 'b': put_text(o, "%d", cut->before); break;
        case 'c': put_text(o, "%d", cut->center); break;
        case 'a': put_text(o, "%d", cut->after); break;
        case 't': put_text(o, "%.*f", c->decimals, depth * pow(10, c->shift)); break;
        case 'B': put_text(o, "%s", hsv_segment(c, BEFORE, cut->before)); break;
        case 'C': put_text(o, "%s", hsv_segment(c, CENTER, cut->center)); break;
        case 'A': put_text(o, "%s", hsv_segment(c, AFTER, cut->after)); break;
        case 'T': hsv_format(c, o, hsv_segment(c, TIME, depth), cut, true); break;
        case 'd': put_text(o, "%s", hsv_arrow(cut)); break;
        case 's': put_text(o, "%d", cut->total); break;
        case 'p': put_text(o, "%d", cut->most > 0 ? (int)floor((double)cut->total / cut->most * 100 + 0.5) : 0); break;
        case '%': put_text(o, "%%"); break;
        case 'n': put_text(o, "\n"); break;
        default: put_text(o, "%%%c", *text);
        }
    }
}
// kind: NORMAL, HEAD or LINK. The text and its colour.
static void hsv_judge(const struct hsv *c, const struct cut *cut, char *out, size_t size, float color[4]) {
    static const struct judgment other = { 0, "%s", { 1, 1, 1, 1 }, false };
    const struct judgment *j = &other, *above = &other;
    if (cut->kind == LINK) j = &c->link;
    else for (int i = 0; i < c->list[cut->kind].count; i++) {
        if (c->list[cut->kind].at[i].threshold > cut->total) continue;
        j = &c->list[cut->kind].at[i];
        if (i) above = j - 1;
        break;
    }
    const double range = above->threshold - j->threshold;
    double t = j->fade && range != 0 ? (cut->total - j->threshold) / range : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    for (int i = 0; i < 4; i++) color[i] = j->color[i] + (above->color[i] - j->color[i]) * (float)t;
    struct hsv_out o = { out, out + size };
    out[0] = 0;
    switch (c->display) {
    case FORMAT: hsv_format(c, &o, j->text, cut, false); break;
    case TEXT_ONLY: put_text(&o, "%s", j->text); break;
    case NUMERIC: put_text(&o, "%d", cut->total); break;
    case SCORE_ON_TOP: put_text(&o, "%d\n%s\n", cut->total, j->text); break;
    case DIRECTIONS: put_text(&o, "%s\n%s\n", j->text, hsv_arrow(cut)); break;
    default: put_text(&o, "%s\n%d\n", j->text, cut->total);
    }
}

// HsvConfigModel.Default.
#define HSV_DEFAULT "{\"majorVersion\":3,\"minorVersion\":7,\"patchVersion\":0,\"displayMode\":\"format\",\"doIntermediateUpdates\":true," \
    "\"judgments\":[{\"threshold\":115,\"text\":\"<size=150%><u>%s</u></size>\",\"color\":[1,1,1,1]},{\"threshold\":110,\"text\":\"%B<size=120%>%C%s</u></size>%A\",\"color\":[0,0.5,1,1]}," \
    "{\"threshold\":105,\"text\":\"%B%C%s</u>%A\",\"color\":[0,1,0,1]},{\"threshold\":100,\"text\":\"%B%C%s</u>%A\",\"color\":[1,1,0,1]}," \
    "{\"threshold\":50,\"text\":\"%B<size=80%>%s</size>%A\",\"color\":[1,0,0,1],\"fade\":true},{\"threshold\":0,\"text\":\"%B<size=80%>%s</size>%A\",\"color\":[1,0,0,1]}]," \
    "\"chainHeadJudgments\":[{\"threshold\":85,\"text\":\"<size=150%><u>%s</u></size>\",\"color\":[1,1,1,1]},{\"threshold\":80,\"text\":\"%B<size=120%>%C%s</u></size>\",\"color\":[0,0.5,1,1]}," \
    "{\"threshold\":75,\"text\":\"%B%C%s</u>\",\"color\":[0,1,0,1]},{\"threshold\":70,\"text\":\"%B%C%s</u>\",\"color\":[1,1,0,1]}," \
    "{\"threshold\":35,\"text\":\"%B<size=80%>%s</size>\",\"color\":[1,0,0,1],\"fade\":true},{\"threshold\":0,\"text\":\"%B<size=80%>%s</size>\",\"color\":[1,0,0,1]}]," \
    "\"chainLinkDisplay\":{\"text\":\"<alpha=#80><size=80%>%s\",\"color\":[1,1,1,1]}," \
    "\"beforeCutAngleJudgments\":[{\"threshold\":70,\"text\":\" + \"},{\"threshold\":0,\"text\":\"<color=#ff4f4f> - </color>\"}]," \
    "\"accuracyJudgments\":[{\"threshold\":15,\"text\":\"<u>\"},{\"threshold\":0,\"text\":\"\"}]," \
    "\"afterCutAngleJudgments\":[{\"threshold\":30,\"text\":\" + \"},{\"threshold\":0,\"text\":\"<color=#ff4f4f> - </color>\"}]}"
