// Leaderboards: the world's scores for your songs, from ScoreSaber or BeatLeader, in the game's own list next to a song.
// It only reads. Scores can't be sent from here: both services accept them only from their own mods for PC and Quest.
// It was a part of OrBeats until 0.10. SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_helpers.h"
#include "http.h"

ORB_CHOICE(service, "Scores from", 0, "ScoreSaber", "BeatLeader")
ORB_SWITCH(details, "Show accuracy and pp", true)

#define VIEW "PlatformLeaderboardViewController"
#define ROW "LeaderboardTableView/ScoreData"
#define METHODS(X) \
    X(object, "UnityEngine.Component", "get_gameObject", 0) \
    X(active, "UnityEngine.GameObject", "SetActive", 1) \
    X(stats, VIEW, "RefreshLevelStats", 0) \
    X(base_destroy, "HMUI.ViewController", "OnDestroy", 0) \
    X(set_scores, "LeaderboardTableView", "SetScores", 2) \
    X(row_new, ROW, ".ctor", 4) \
    X(loading, "LoadingControl", "ShowLoading", 1) \
    X(text, "LoadingControl", "ShowText", 2) \
    X(hide, "LoadingControl", "Hide", 0) \
    X(set_cells, "HMUI.IconSegmentedControl", "SetData", 1) \
    X(select, "HMUI.SegmentedControl", "SelectCellWithNumber", 1) \
    X(cell_new, "HMUI.IconSegmentedControl/DataItem", ".ctor", 3) \
    X(best, "PlayerData", "TryGetPlayerLevelStatsData", 1) \
    X(tex_new, "UnityEngine.Texture2D", ".ctor", 2) \
    X(tex_pixels, "UnityEngine.Texture2D", "SetPixels32", 1) \
    X(tex_apply, "UnityEngine.Texture2D", "Apply", 0) \
    X(sprite_new, "UnityEngine.Sprite", "Create", 5)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define FIELDS(X) \
    X(table, VIEW, "_leaderboardTableView") \
    X(scope, VIEW, "_scopeSegmentedControl") \
    X(wait, VIEW, "_loadingControl") \
    X(scores, VIEW, "_scores") \
    X(key, VIEW, "_beatmapKey") \
    X(request, VIEW, "_getScoresAsyncRequest") \
    X(globe, VIEW, "_globalLeaderboardIcon") \
    X(around, VIEW, "_aroundPlayerLeaderboardIcon") \
    X(player, VIEW, "_playerDataModel") \
    X(data, "PlayerDataModel", "_playerData") \
    X(high, "PlayerLevelStatsData", "_highScore") \
    X(valid, "PlayerLevelStatsData", "_validScore") \
    X(selected, "HMUI.SegmentedControl", "_selectedCellNumber") \
    X(mode, "BeatmapCharacteristicSO", "_serializedName")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
static BsClass *c_row, *c_cell, *c_texture, *c_color;
static BsMethod *(*il2cpp_method_named)(BsClass *, const char *, int);

struct key { void *mode; int difficulty, unused; void *level; };  // BeatmapKey
enum { UP, TOP, AROUND, DOWN, CELLS };

static void *g_view;                // The leaderboard that is open.
static uint32_t g_hold;
static struct board_job g_job;      // What it shows.
static int g_shown_service, g_shown_details;
static bool g_more, g_moving;
static int g_first;                 // The rank in the first row.

// ---------------------------------------------------------------- the thread that asks the services

static OrbisPthreadMutex g_lock;
static struct { struct board_job job; int number; } g_wanted;                       // Guarded by g_lock, as is:
static struct { struct board board; enum board_result result; int number; } g_done;
static volatile int g_number;       // Of the newest question. Older ones stop.
static int g_working;
static bool cancelled(void) { return g_working != g_number; }

static void *work(void *unused) {
    (void)unused;
    static char body[BOARD_BODY];
    static struct json_reader json;
    static struct { struct board_job job; struct board board; enum board_result result; uint64_t until; } kept[8];  // Going back and forth between songs asks nobody.
    static struct board board;
    for (int next = 0;;) {
        struct board_job job;
        scePthreadMutexLock(&g_lock);
        const bool fresh = g_wanted.number != g_working && g_wanted.number == g_number;
        if (fresh) job = g_wanted.job, g_working = g_wanted.number;
        scePthreadMutexUnlock(&g_lock);
        if (!fresh) { sceKernelUsleep(30000); continue; }
        enum board_result result = BOARD_OFFLINE;
        const uint64_t now = sceKernelGetProcessTime();
        int found = -1;
        for (int i = 0; i < 8; i++) if (kept[i].until > now && !memcmp(&kept[i].job, &job, sizeof(job))) found = i;
        if (found >= 0) result = kept[found].result, board = kept[found].board;
        else {
            struct http http;
            if (http_open(&http)) {
                struct http_job context = { &http, cancelled, now + 40 * 1000000ull };
                result = board_load(&(struct board_reader){ http_fetch, &context, body, &json }, &job, &board);
                http_close(&http);
            }
            if (cancelled()) continue;
            kept[next].job = job, kept[next].board = board, kept[next].result = result;
            kept[next].until = sceKernelGetProcessTime() + (result == BOARD_OK ? 180 : result == BOARD_BUSY || result == BOARD_NONE ? 60 : 5) * 1000000ull;
            next = (next + 1) % 8;
        }
        scePthreadMutexLock(&g_lock);
        g_done.board = board, g_done.result = result, g_done.number = g_working;
        scePthreadMutexUnlock(&g_lock);
    }
    return NULL;
}
static void ask(const struct board_job *job) {  // NULL: nothing any more.
    scePthreadMutexLock(&g_lock);
    g_number++;
    if (job) g_wanted.job = *job, g_wanted.number = g_number;
    scePthreadMutexUnlock(&g_lock);
}

// ---------------------------------------------------------------- the list

static void show(void *component, bool on) {
    void *object = bs_alive(component) ? BS_CODE(m_object, void *, void *)(component, m_object) : NULL;
    if (object) BS_CODE(m_active, void, void *, bool)(object, on, m_active);
}
static void say(const char *text) {
    void *wait = BS_FIELD(void *, g_view, f_wait);
    if (bs_alive(wait)) BS_CODE(m_text, void, void *, void *, bool)(wait, il2cpp_string_new(text), false, m_text);
}
static void fill(const struct board *b) {
    void *list = BS_FIELD(void *, g_view, f_scores), *table = BS_FIELD(void *, g_view, f_table);
    BsClass *type = *(BsClass **)list;
    BsMethod *clear = il2cpp_method_named(type, "Clear", 0), *add = il2cpp_method_named(type, "Add", 1);
    if (!clear || !add) return;
    BS_CODE(clear, void, void *)(list, clear);
    for (int i = 0; b && i < b->count; i++) {
        char text[400];
        board_text(text, sizeof(text), &b->row[i], orb_on(&details));
        void *row = il2cpp_object_new(c_row);
        BS_CODE(m_row_new, void, void *, int, void *, int, bool)(row, b->row[i].score, il2cpp_string_new(text), b->row[i].rank, b->row[i].combo, m_row_new);
        BS_CODE(add, void, void *, void *)(list, row, add);
    }
    show(table, true);
    BS_CODE(m_set_scores, void, void *, void *, int)(table, list, b ? b->special : -1, m_set_scores);
}

static bool ascii(void *string, char *out, size_t size) {
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    if (n < 1 || (size_t)n >= size) return false;
    for (int i = 0; i < n; i++) {
        const uint16_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i);
        if (c < 33 || c > 126) return false;
        out[i] = (char)c;
    }
    out[n] = 0;
    return true;
}
// OrBeats writes the hash of the original map next to every song: "ORBSSRC1", the song's name, 64 bytes, the hash, one byte, a checksum.
static bool hash_of(const char *level, char hash[41]) {
    enum { SIZE = 158, NAME = 37, HASH = 109, SUM = 150 };
    char path[160];
    unsigned char raw[SIZE + 1];
    if (strlen(level) != NAME || strncmp(level, "bsd_additive_", 13) || !board_word(level + 13)) return false;
    snprintf(path, sizeof(path), ORB_HOME "/songs/%s-score-source.bin", level);
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    const int64_t n = (int64_t)sceKernelRead(fd, raw, sizeof(raw));
    sceKernelClose(fd);
    if (n != SIZE || memcmp(raw, "ORBSSRC1", 8) || memcmp(raw + 8, level, NAME)) return false;
    uint64_t sum = 14695981039346656037ull, stored = 0;
    for (int i = 0; i < SUM; i++) sum = (sum ^ raw[i]) * 1099511628211ull;
    for (int i = 0; i < 8; i++) stored |= (uint64_t)raw[SUM + i] << 8 * i;
    memcpy(hash, raw + HASH, 40), hash[40] = 0;
    return sum == stored && board_word(hash);
}

static void load(void) {
    g_job.service = service.now ? BEATLEADER : SCORESABER;
    g_shown_service = service.now, g_shown_details = details.now, g_more = false, g_first = 1;
    fill(NULL);
    void *wait = BS_FIELD(void *, g_view, f_wait);
    if (bs_alive(wait)) BS_CODE(m_loading, void, void *, void *)(wait, il2cpp_string_new(service.now ? "BeatLeader" : "ScoreSaber"), m_loading);
    ask(&g_job);
}
static void choose(int cell) {
    void *scope = BS_FIELD(void *, g_view, f_scope);
    if (!bs_alive(scope)) return;
    g_moving = true;
    BS_CODE(m_select, void, void *, int)(scope, cell, m_select);
    g_moving = false;
}
// The song has changed, or the view has just opened.
static void begin(void) {
    const struct key *key = &BS_FIELD(struct key, g_view, f_key);
    char level[81], hash[41];
    ask(NULL);
    fill(NULL);
    memset(&g_job, 0, sizeof(g_job));  // Whole, because jobs are compared.
    if (!key->level || !key->mode) return;
    if (!ascii(key->level, level, sizeof(level)) || strncmp(level, "bsd_additive_", 13)) { say("Scores are only shown for songs from OrBeats"); return; }
    if (!hash_of(level, hash)) { say("Install this map again to see its scores"); return; }
    if (!ascii(BS_FIELD(void *, key->mode, f_mode), g_job.mode, sizeof(g_job.mode)) || !board_word(g_job.mode)) { g_job.mode[0] = 0; say("No scores for this kind of map"); return; }
    memcpy(g_job.hash, hash, sizeof(hash));
    g_job.difficulty = key->difficulty;
    void *player = BS_FIELD(void *, g_view, f_player), *all = bs_alive(player) ? BS_FIELD(void *, player, f_data) : NULL;
    void *mine = all ? BS_CODE(m_best, void *, void *, const struct key *)(all, key, m_best) : NULL;
    if (mine && BS_FIELD(bool, mine, f_valid)) g_job.own = BS_FIELD(int, mine, f_high);
    choose(TOP);
    load();
}

// ---------------------------------------------------------------- the buttons beside the list

static void *arrow(bool up) {  // The game has no fitting picture, so two triangles are drawn.
    enum { SIZE = 64 };
    static void *made[2];
    if (bs_alive(made[up])) return made[up];
    void *texture = il2cpp_object_new(c_texture), *pixels = il2cpp_array_new(c_color, SIZE * SIZE);
    if (!texture || !pixels) return NULL;
    BS_CODE(m_tex_new, void, void *, int, int)(texture, SIZE, SIZE, m_tex_new);
    for (int y = 0; y < SIZE; y++) for (int x = 0; x < SIZE; x++) {
        const float down = (float)(up ? SIZE - 1 - y : y) - 16, half = down * 0.75f, side = x < SIZE / 2 ? SIZE / 2 - 0.5f - (float)x : (float)x - SIZE / 2 + 0.5f;  // Row 0 is the lowest.
        const float inside = down < 0 || down > 32 ? 0 : half - side + 0.5f;
        BS_FIELD(uint32_t, pixels, 0x20 + 4 * (y * SIZE + x)) = 0x00FFFFFFu | (uint32_t)(inside <= 0 ? 0 : inside >= 1 ? 255 : inside * 255) << 24;
    }
    BS_CODE(m_tex_pixels, void, void *, void *)(texture, pixels, m_tex_pixels);
    BS_CODE(m_tex_apply, void, void *)(texture, m_tex_apply);
    struct { float x, y, w, h; } rect = { 0, 0, SIZE, SIZE };
    struct { float x, y; } middle = { 0.5f, 0.5f };
    made[up] = ((void *(*)(void *, __typeof__(rect), __typeof__(middle), float, uint32_t, BsMethod *))*(void *const *)m_sprite_new)(texture, rect, middle, 100, 0, m_sprite_new);
    if (made[up]) il2cpp_gchandle_new(made[up], false), il2cpp_gchandle_new(texture, false);  // Kept until the game ends.
    return made[up];
}
static void buttons(void) {
    void *scope = BS_FIELD(void *, g_view, f_scope), *cells = il2cpp_array_new(c_cell, CELLS);
    void *const icon[CELLS] = { arrow(true), BS_FIELD(void *, g_view, f_globe), BS_FIELD(void *, g_view, f_around), arrow(false) };
    static const char *const hint[CELLS] = { "Previous page", "Top scores", "Around your best score", "Next page" };
    if (!bs_alive(scope) || !cells) return;
    for (int i = 0; i < CELLS; i++) {
        void *cell = il2cpp_object_new(c_cell);
        BS_CODE(m_cell_new, void, void *, void *, void *, bool)(cell, icon[i], il2cpp_string_new(hint[i]), true, m_cell_new);
        BS_SET_ITEM(cells, i, cell);
    }
    show(scope, true);
    g_moving = true;
    BS_CODE(m_set_cells, void, void *, void *)(scope, cells, m_set_cells);
    g_moving = false;
}
static void pressed(int cell) {
    if (!g_job.mode[0]) return;
    if (cell == UP || cell == DOWN) {
        choose(g_job.around ? AROUND : TOP);
        if (cell == DOWN ? !g_more : g_job.around ? g_first <= 1 : !g_job.page) return;
        g_job.page += cell == DOWN ? 1 : -1;
    } else {
        g_job.around = cell == AROUND, g_job.page = 0;
        if (g_job.around && !g_job.own) { ask(NULL), fill(NULL), g_more = false, say("Finish this song to see where your score stands"); return; }
    }
    load();
}

// ---------------------------------------------------------------- hooks

static void (*o_data)(void *, const struct key *, BsMethod *);
static void (*o_open)(void *, bool, bool, bool, BsMethod *);
static void (*o_close)(void *, bool, bool, BsMethod *);
static void (*o_destroy)(void *, BsMethod *);
static void (*o_cell)(void *, void *, int, void *, BsMethod *);
static void (*o_frame)(void *, BsMethod *);

// The view keeps no list of its own while this mod runs: the game's part of it would wait for the PlayStation Network.
static bool usable(void *self) {
    return BS_FIELD(void *, self, f_table) && BS_FIELD(void *, self, f_wait) && BS_FIELD(void *, self, f_scores) && !BS_FIELD(void *, self, f_request);
}
static void leave(void) {
    ask(NULL);
    g_view = NULL;
    if (g_hold) il2cpp_gchandle_free(g_hold), g_hold = 0;
}
static void hk_data(void *self, const struct key *key, BsMethod *method) {
    (void)method;
    if (!key) return;
    BS_SET(self, f_key, key->mode);
    BS_FIELD(int, self, f_key + 8) = key->difficulty;
    BS_SET(self, f_key + 16, key->level);
    BS_CODE(m_stats, void, void *)(self, m_stats);
    if (g_view == self) begin();
}
static void hk_open(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    (void)first, (void)added, (void)enabling, (void)method;
    leave();
    if (!usable(self)) { bs_log("the leaderboard looks different and stays empty"); return; }
    g_hold = il2cpp_gchandle_new(self, true);
    g_view = self;
    buttons();
    begin();
}
static void hk_close(void *self, bool removed, bool disabling, BsMethod *method) {
    (void)removed, (void)disabling, (void)method;
    if (g_view != self) return;
    void *wait = BS_FIELD(void *, self, f_wait);
    if (bs_alive(wait)) BS_CODE(m_hide, void, void *)(wait, m_hide);
    leave();
}
static void hk_destroy(void *self, BsMethod *method) {
    (void)method;
    if (g_view == self) leave();
    BS_CODE(m_base_destroy, void, void *)(self, m_base_destroy);
}
static void hk_cell(void *self, void *cell, int transition, void *owner, BsMethod *method) {
    o_cell(self, cell, transition, owner, method);
    static int last = TOP;
    if (!g_view || self != BS_FIELD(void *, g_view, f_scope)) return;
    const int now = BS_FIELD(int, self, f_selected);
    if (!g_moving && now != last && now >= 0 && now < CELLS) { last = now; pressed(now); }
    last = BS_FIELD(int, self, f_selected);
}
static void hk_frame(void *self, BsMethod *method) {
    o_frame(self, method);
    if (!g_view || !bs_alive(g_view)) return;
    if (g_job.mode[0] && (g_shown_service != service.now || g_shown_details != details.now)) { g_job.page = 0; load(); return; }
    static struct board board;
    static int seen;
    scePthreadMutexLock(&g_lock);
    const bool fresh = g_done.number == g_number && g_done.number != seen;
    const enum board_result result = g_done.result;
    if (fresh) board = g_done.board, seen = g_done.number;
    scePthreadMutexUnlock(&g_lock);
    if (!fresh) return;
    static const char *const words[] = { "", "No scores for this map yet", "Too many requests. Wait a minute, then choose the song again", "No connection to the scores", "The scores could not be read", "" };
    bs_log("%s: answer %d, %d of %d scores", service.now ? "BeatLeader" : "ScoreSaber", result, board.count, board.total);
    g_more = result == BOARD_OK && board.more, g_first = board.count ? board.row[0].rank : 1;
    if (result != BOARD_OK) { say(words[result]); return; }
    fill(&board);
    void *wait = BS_FIELD(void *, g_view, f_wait);
    if (bs_alive(wait)) BS_CODE(m_hide, void, void *)(wait, m_hide);
}

static bool start(void) {
    if (!bs_runtime_ready()) return false;
    bool all = (il2cpp_method_named = (BsMethod *(*)(BsClass *, const char *, int))orb->runtime("il2cpp_class_get_method_from_name")) != NULL;
#define X(id, cls, name, argc) all &= (m_##id = bs_method(cls, name, argc)) != NULL;
    METHODS(X)
#undef X
#define X(id, cls, name) all &= (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
    all &= (c_row = bs_class(ROW)) && (c_cell = bs_class("HMUI.IconSegmentedControl/DataItem")) && (c_texture = bs_class("UnityEngine.Texture2D")) && (c_color = bs_class("UnityEngine.Color32"));
    if (!all) return false;
    if (!(bs_hook(VIEW, "SetData", 1, (void *)hk_data, (void **)&o_data) && bs_hook(VIEW, "DidActivate", 3, (void *)hk_open, (void **)&o_open)
          && bs_hook(VIEW, "DidDeactivate", 2, (void *)hk_close, (void **)&o_close) && bs_hook(VIEW, "OnDestroy", 0, (void *)hk_destroy, (void **)&o_destroy)
          && bs_hook("HMUI.SegmentedControl", "HandleCellSelectionDidChange", 3, (void *)hk_cell, (void **)&o_cell)
          && bs_hook("VRUIControls.VRInputModule", "Process", 0, (void *)hk_frame, (void **)&o_frame))) return false;
    OrbisPthread thread;
    if (scePthreadMutexInit(&g_lock, NULL, "OrBeatsBoards") < 0 || scePthreadCreate(&thread, NULL, work, NULL, "OrBeatsBoards") != 0) { bs_log("no thread for the scores"); return false; }
    scePthreadDetach(thread);
    return true;
}
ORB_MOD("Leaderboards", start, &service, &details)
