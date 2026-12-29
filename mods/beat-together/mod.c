// BeatTogether: the game's own multiplayer on the servers of BeatTogether, and custom songs in it.
// The servers, and how the game is pointed to them: BeatTogether for Quest (BeatTogether/BeatTogether.Quest fab081d, MIT). What modded players tell each
// other: MultiplayerCore for Quest (EnderdracheLP/MultiplayerCore.Quest ead38e4, MIT). Both in LICENSE.upstream.
//
// Different on the PS4:
// - The game asks PSN who plays, and whether there is PlayStation Plus. Both are for Sony's service, which is not used here, so with another server the
//   player gets a random number, kept on the console, and those two questions are answered here. Purchases are none of this mod's business: the game still
//   checks itself whether you own its songs.
// - A mod can't add classes to the game. So the messages of MultiplayerCore are read from, and added to, the packets themselves (packets.h).
// - Songs from OrBeats have IDs of their own. On the way to other players they become custom_level_<hash>, and back.
// SPDX-License-Identifier: GPL-3.0-only
#include <orbis/libkernel.h>
#include <stdlib.h>
#include "orbeats_helpers.h"
#include "../songcore/details.h"
#include "packets.h"

ORB_CHOICE(where, "Server", 0, "BeatTogether", "Your own", "None: the game's own")
ORB_CHOICE(called, "Your name for the others", 0, "The one on your PS4", "Player and a number")
ORB_SWITCH(custom, "Custom songs", true)

enum { BEAT_TOGETHER, OWN_SERVER, STOCK, SONGS = 1000, OTHERS = 24 };
#define PLAYS_AS "1.40.8"  // The version for PC and Quest that speaks the same protocol as 2.04 for PS4. The servers know the protocols by these numbers, and a room turns away every other 1.40.
#define MODE "MultiplayerModeSelectionFlowCoordinator"
#define LISTS "LevelFilteringNavigationController"
#define KEY "BeatmapKeyNetSerializable"

#define SESSIONS "BGNet.Core.GameLift.GameLiftPlayerSessionProvider"
#define QUICK "JoinQuickPlayViewController"
#define FIELDS(X) \
    X(hard_list, QUICK, "_beatmapDifficultyDropdown") X(pack_list, QUICK, "_songPacksDropdown") X(hard_all, "BeatmapDifficultyDropdown", "<includeAllDifficulties>k__BackingField") \
    X(hard_data, "BeatmapDifficultyDropdown", "_beatmapDifficultyData") X(pack_ready, "QuickPlaySongPacksDropdown", "_initialized") X(pack_given, "QuickPlaySongPacksDropdown", "_quickPlaySongPacksOverride") \
    X(quick_packs, "QuickPlaySetupData", "quickPlayAvailablePacksOverride") \
    X(account_flag, SESSIONS, "_xPlatformAuthFeatureFlag") X(account_on, "XPlatformAuthFeatureFlag", "<UseXPlatformAuth>k__BackingField") \
    X(provided, "HMUI.FlowCoordinator", "_viewControllersWereProvided") X(first_screen, "HMUI.FlowCoordinator", "_providedMainViewController") X(joining, MODE, "_joiningLobbyViewController") \
    X(unified, MODE, "_unifiedNetworkPlayerModel") X(status, MODE, "_multiplayerStatusModel") X(config, "MultiplayerStatusModel", "_networkConfig") \
    X(gamelift, "UnifiedNetworkPlayerModel", "_gameLiftNetworkPlayerModel") \
    X(api, "NetworkConfigSO", "_graphUrl") X(status_url, "NetworkConfigSO", "_multiplayerStatusUrl") X(quick_url, "NetworkConfigSO", "_quickPlaySetupUrl") \
    X(most, "NetworkConfigSO", "_maxPartySize") X(force, "NetworkConfigSO", "_forceGameLift") \
    X(ssl, "IgnoranceCore.IgnoranceClient", "UseSsl") X(validate, "IgnoranceCore.IgnoranceClient", "ValidateCertificate") \
    X(manager, "PS4PlatformUserModel", "_ps4PlatformManager") X(ps4_name, "PS4PlatformManager", "_userName") \
    X(token_user, "PlatformAuthenticationTokenProvider", "_userId") X(token_name, "PlatformAuthenticationTokenProvider", "_userName") \
    X(at_platform, "AuthenticationToken", "platform") X(at_user, "AuthenticationToken", "userId") X(at_name, "AuthenticationToken", "userName") X(at_token, "AuthenticationToken", "sessionToken") \
    X(writer, "ConnectedPlayerManager", "_reliableDataWriter") X(written, "LiteNetLib.Utils.NetDataWriter", "_position") \
    X(data, "LiteNetLib.Utils.NetDataReader", "_data") X(position, "LiteNetLib.Utils.NetDataReader", "_position") X(size, "LiteNetLib.Utils.NetDataReader", "_dataSize") \
    X(key_level, KEY, "<levelID>k__BackingField") X(key_mode, KEY, "<beatmapCharacteristicSerializedName>k__BackingField") X(key_difficulty, KEY, "<difficulty>k__BackingField") \
    X(checker_model, "NetworkPlayerEntitlementChecker", "_beatmapLevelsModel") X(list_model, LISTS, "_beatmapLevelsModel") X(pack_id, "BeatmapLevelPack", "packID") \
    X(name, "BeatmapLevel", "songName") X(sub, "BeatmapLevel", "songSubName") X(artist, "BeatmapLevel", "songAuthorName") X(mappers, "BeatmapLevel", "allMappers") \
    X(bpm, "BeatmapLevel", "beatsPerMinute") X(duration, "BeatmapLevel", "songDuration") X(basic, "BeatmapLevel", "_beatmapBasicDatas") X(keys, "BeatmapLevel", "_beatmapKeysCache") \
    X(id_mode, "BeatmapKey", "beatmapCharacteristic") X(id_difficulty, "BeatmapKey", "difficulty") \
    X(ticking, "MultiplayerPsPlusFeatureNotifier", "_coroutine") X(mode_name, "BeatmapCharacteristicSO", "_serializedName") X(cover, "LevelBar", "_defaultArtworkImage")
#define METHODS(X) \
    X(hard_start, "BeatmapDifficultyDropdown", "Start", 0) X(hard_end, "BeatmapDifficultyDropdown", "OnDestroy", 0) \
    X(plus, "PS4PSPlusHelper", "GetPremiumStatusAsync", 1) X(online, "PS4OnlineServicesAvailabilityModel", "GetOnlineServicesAvailabilityAsync", 0) X(provide, "HMUI.FlowCoordinator", "ProvideInitialViewControllers", 5) \
    X(user, "PS4PlatformUserModel", "GetUserInfo", 1) \
    X(token, "PlatformAuthenticationTokenProvider", "GetAuthenticationToken", 0) X(entitled, "NetworkPlayerEntitlementChecker", "GetEntitlementStatus", 1) \
    X(info_new, "UserInfo", ".ctor", 3) X(state, "MultiplayerSessionManager", "SetLocalPlayerState", 2) X(put, "LiteNetLib.Utils.NetDataWriter", "Put", 3) \
    X(level_new, "BeatmapLevel", ".ctor", 17) X(keys, "BeatmapLevel", "GetBeatmapKeys", 0) X(media_new, "StaticPreviewMediaData", ".ctor", 2) \
    X(pack_of, "BeatmapLevelsModel", "GetLevelPackForLevelId", 1) X(level_of, "BeatmapLevelsModel", "GetBeatmapLevel", 1) X(mask_of, "SongPackMask", "op_Implicit", 1) X(all, "UnityEngine.Resources", "FindObjectsOfTypeAll", 1)
#define CLASSES(X) \
    X(config, "NetworkConfigSO") X(info, "UserInfo") X(byte, "System.Byte") X(string, "System.String") X(level, "BeatmapLevel") X(media, "StaticPreviewMediaData") X(bar, "LevelBar")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
CLASSES(X)
#undef X
#define MORE_IL2CPP(X) \
    X(void *, runtime_invoke, (BsMethod *, void *, void **, void **)) X(const char *, class_get_name, (BsClass *)) X(BsMethod *, class_get_methods, (BsClass *, void **)) \
    X(BsMethod *, class_get_method_from_name, (BsClass *, const char *, int)) X(void *, class_get_field_from_name, (BsClass *, const char *)) X(size_t, field_get_offset, (void *)) \
    X(const void *, field_get_type, (void *)) X(BsClass *, class_from_type, (const void *)) X(const char *, method_get_name, (BsMethod *)) \
    X(uint32_t, method_get_param_count, (BsMethod *)) X(const void *, method_get_param, (BsMethod *, uint32_t)) X(const void *, method_get_return_type, (BsMethod *)) X(int32_t, array_element_size, (BsClass *))
#define X(ret, name, args) static ret (*il2cpp_##name) args;
MORE_IL2CPP(X)
#undef X

static bool ascii(void *string, char *out, int room) {
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    out[0] = 0;
    if (n < 1 || n >= room) return false;
    for (int i = 0; i < n; i++) { const uint16_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i); if (c < 32 || c > 126) return out[0] = 0, false; out[i] = (char)c; }
    return out[n] = 0, true;
}
static void utf8(void *string, char *out, size_t room) {
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    size_t at = 0;
    for (int i = 0; i < n && at + 5 < room; i++) {
        uint32_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i), low = i + 1 < n ? BS_FIELD(uint16_t, string, 0x16 + 2 * i) : 0;
        if (c >= 0xD800 && c < 0xDC00 && low >= 0xDC00 && low < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00), i++;
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        if (c < 0x80) out[at++] = (char)c;
        else if (c < 0x800) out[at++] = (char)(0xC0 | c >> 6), out[at++] = (char)(0x80 | (c & 63));
        else if (c < 0x10000) out[at++] = (char)(0xE0 | c >> 12), out[at++] = (char)(0x80 | (c >> 6 & 63)), out[at++] = (char)(0x80 | (c & 63));
        else out[at++] = (char)(0xF0 | c >> 18), out[at++] = (char)(0x80 | (c >> 12 & 63)), out[at++] = (char)(0x80 | (c >> 6 & 63)), out[at++] = (char)(0x80 | (c & 63));
    }
    out[at] = 0;
}
static void *text(const char *s) { return il2cpp_string_new(s); }
static void *keep(void *object) { if (object) il2cpp_gchandle_new(object, false); return object; }  // Until the game ends.

// A finished Task<T> with this value, for a method that returns one. NULL when it can't be made; then the game's own method has to answer.
// `method` is one that was looked up. What a hook gets as its last argument is only right when the game calls through an interface; otherwise it is anything.
static void *done(BsMethod *method, void *value) {
    BsClass *task = il2cpp_class_from_type(il2cpp_method_get_return_type(method));
    void *it = NULL, *thrown = NULL, *with[] = { value };
    for (BsMethod *m; task && (m = il2cpp_class_get_methods(task, &it));) {
        if (strcmp(il2cpp_method_get_name(m), ".ctor") || il2cpp_method_get_param_count(m) != 1) continue;
        BsClass *takes = il2cpp_class_from_type(il2cpp_method_get_param(m, 0));
        if (!takes || !strncmp(il2cpp_class_get_name(takes), "Func", 4)) continue;  // The other one starts a function.
        void *made = il2cpp_object_new(task);
        if (made) il2cpp_runtime_invoke(m, made, with, &thrown);
        if (made && !thrown) return made;
        break;
    }
    bs_log("no finished task for %s", il2cpp_method_get_name(method));
    return NULL;
}

// ---------------------------------------------------------------- the server

static struct server g_server;
static int g_used = STOCK;             // What the game has been told last.
static bool g_said, g_inside, g_new_status, g_new_quick, g_new_lists;  // Between opening and leaving multiplayer; whether the answers of another server have to go.
static struct { void *api, *status, *quick; int most; bool force, known; } g_stock;
static bool ours(void) { return g_used != STOCK; }

static bool own_server(struct server *s) {
    static char room[2001];
    static struct json_reader reader;
    const int fd = sceKernelOpen(ORB_HOME "/beat-together.json", 0, 0);
    if (fd < 0) return false;
    const int64_t n = (int64_t)sceKernelRead(fd, room, sizeof(room));
    sceKernelClose(fd);
    if (n <= 0 || n >= (int64_t)sizeof(room)) return false;
    room[n] = 0;
    struct json *all = json_parse(&reader, room), *api = json_get(all, "ApiUrl"), *status = json_get(all, "StatusUri");
    if (!api || !status || api->type != 's' || status->type != 's' || !good_url(api->str) || !good_url(status->str)) return false;
    const double most = json_num(all, "MaxPartySize", 20);
    strcpy(s->api, api->str), strcpy(s->status, status->str);
    s->most = most >= 2 && most <= 126 ? (int)most : 20, s->plain = json_true(all, "DisableSsl", true);  // 128 numbers for players, two of them are taken.
    return true;
}
static void use_server(void *config) {
    int to = where.now;
    if (!g_stock.known) {
        g_stock.api = keep(BS_FIELD(void *, config, f_api)), g_stock.status = keep(BS_FIELD(void *, config, f_status_url)), g_stock.quick = keep(BS_FIELD(void *, config, f_quick_url));
        g_stock.most = BS_FIELD(int, config, f_most), g_stock.force = BS_FIELD(bool, config, f_force), g_stock.known = true;
    }
    struct server s = { "http://master.beattogether.systems:8989", "http://master.beattogether.systems/status", 20, true };
    if (to == OWN_SERVER && !own_server(&s)) bs_log("no server in " ORB_HOME "/beat-together.json: it needs ApiUrl and StatusUri. The game's own is used"), to = STOCK;
    if (to == g_used && (to == STOCK || !memcmp(&s, &g_server, sizeof(s)))) return;
    g_used = to, g_server = s, g_new_status = g_new_quick = g_new_lists = true;
    char quick[sizeof(s.status) + 20];  // What can be chosen for Quick Play, at the address where PC and Quest look for it.
    snprintf(quick, sizeof(quick), "%s/mp_override.json", s.status);
    BS_SET(config, f_api, ours() ? text(s.api) : g_stock.api), BS_SET(config, f_status_url, ours() ? text(s.status) : g_stock.status), BS_SET(config, f_quick_url, ours() ? text(quick) : g_stock.quick);
    BS_FIELD(int, config, f_most) = ours() ? s.most : g_stock.most, BS_FIELD(bool, config, f_force) = ours() ? true : g_stock.force;
    bs_log("server: %s", ours() ? s.api : "the game's own");
}

// ---------------------------------------------------------------- who plays

// A random number for this profile of the PS4. The server gets it and may show it to the other players of a room.
static const char *own_number(void) {
    static char id[40];  // A file that fills all the room counts as too large.
    if (orb->option_read("beat-together-id", id, sizeof(id)) && strlen(id) == 32 && strspn(id, "0123456789abcdef") == 32) return id;
    uint64_t mix[2] = { 14695981039346656037ull, 1099511628211ull }, from[3] = { sceKernelGetProcessTime(), (uint64_t)(uintptr_t)&mix, (uint64_t)(uintptr_t)il2cpp_string_new };
    uint8_t more[32] = { 0 };
    const int fd = sceKernelOpen("/dev/urandom", 0, 0);
    if (fd >= 0) sceKernelRead(fd, more, sizeof(more)), sceKernelClose(fd);
    for (int i = 0; i < 2; i++) {
        for (size_t k = 0; k < sizeof(from); k++) mix[i] = (mix[i] ^ ((uint8_t *)from)[k]) * 1099511628211ull;
        for (size_t k = 0; k < sizeof(more); k++) mix[i] = (mix[i] ^ more[(k + 16 * (size_t)i) % 32]) * 1099511628211ull;
        from[0] += sceKernelGetProcessTime();
    }
    snprintf(id, 33, "%016lx%016lx", (unsigned long)mix[0], (unsigned long)mix[1]);
    orb->option_write("beat-together-id", id);
    return id;
}
static void *(*o_user)(void *, void *, BsMethod *);
static void *hk_user(void *self, void *cancel, BsMethod *method) {
    if (!ours() || !g_inside) return o_user(self, cancel, method);
    const char *id = own_number();
    void *manager = BS_FIELD(void *, self, f_manager), *name = manager && !called.now ? BS_FIELD(void *, manager, f_ps4_name) : NULL;
    if (!name || !BS_FIELD(int, name, 0x10)) {
        char made[24];
        snprintf(made, sizeof(made), "Player %lu", strtoul((char[]){ id[0], id[1], id[2], id[3], 0 }, NULL, 16) % 9000 + 1000);
        name = text(made);
    }
    void *info = il2cpp_object_new(k_info);
    if (!info) return o_user(self, cancel, method);
    BS_CODE(m_info_new, void, void *, int, void *, void *)(info, 3, text(id), name, m_info_new);  // 3: PS4
    void *task = done(m_user, info);
    return task ? task : o_user(self, cancel, method);
}
// The servers ask PC and Quest for a token of their shop, and the PS4 only for any text.
static void *(*o_token)(void *, BsMethod *);
static void *hk_token(void *self, BsMethod *method) {
    if (!ours()) return o_token(self, method);
    char value[0x40] = { 0 };  // A structure in an object of its own starts at 0x10.
    if (f_at_platform > 0x40 || f_at_user > 0x48 || f_at_name > 0x48 || f_at_token > 0x48) return o_token(self, method);
    BS_FIELD(uint8_t, value, f_at_platform - 0x10) = 4;  // PS4
    BS_FIELD(void *, value, f_at_user - 0x10) = BS_FIELD(void *, self, f_token_user), BS_FIELD(void *, value, f_at_name - 0x10) = BS_FIELD(void *, self, f_token_name);
    BS_FIELD(void *, value, f_at_token - 0x10) = text("OrBeats");
    void *task = done(m_token, value);
    return task ? task : o_token(self, method);
}
// What Sony's service says about this profile. Only the two answers are replaced: the game's own checks around them also show the first screen of multiplayer.
static void *(*o_plus)(void *, void *, BsMethod *), *(*o_online)(void *, BsMethod *);
static void *hk_plus(void *self, void *cancel, BsMethod *method) {
    int authorized = 0;
    void *task = ours() && g_inside ? done(m_plus, &authorized) : NULL;
    return task ? task : o_plus(self, cancel, method);
}
static void *hk_online(void *self, BsMethod *method) {
    int available = 0;
    void *task = ours() && g_inside ? done(m_online, &available) : NULL;
    if (task) bs_log("the game asked whether it may go online: yes");
    return task ? task : o_online(self, method);
}
static void (*o_notifier)(void *, BsMethod *);
static void hk_notifier(void *self, BsMethod *method) { if (!ours()) o_notifier(self, method); }  // Tells Sony's service every second that it is in use.
static void (*o_notifier_end)(void *, BsMethod *);
static void hk_notifier_end(void *self, BsMethod *method) { if (BS_FIELD(void *, self, f_ticking)) o_notifier_end(self, method); }

// ---------------------------------------------------------------- the songs

struct own_song { char level[38], hash[HASH + 1]; };
static struct own_song g_song[SONGS];
static int g_songs = -1;
// OrBeats writes the hash of the original map next to every song: "ORBSSRC1", the song's name, 64 bytes, the hash, one byte, a checksum.
static bool read_hash(struct own_song *s) {
    enum { SIZE = 158, NAME = 37, AT = 109, SUM = 150 };
    char path[160];
    unsigned char raw[SIZE + 1];
    snprintf(path, sizeof(path), ORB_HOME "/songs/%s-score-source.bin", s->level);
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    const int64_t n = (int64_t)sceKernelRead(fd, raw, sizeof(raw));
    sceKernelClose(fd);
    if (n != SIZE || memcmp(raw, "ORBSSRC1", 8) || memcmp(raw + 8, s->level, NAME)) return false;
    uint64_t sum = 14695981039346656037ull, stored = 0;
    for (int i = 0; i < SUM; i++) sum = (sum ^ raw[i]) * 1099511628211ull;
    for (int i = 0; i < 8; i++) stored |= (uint64_t)raw[SUM + i] << 8 * i;
    return sum == stored && hash_copy(s->hash, (const char *)raw + AT);
}
static void find_songs(void) {  // Once: songs can't change while the game runs.
    static char names[4096];
    static const char ending[] = "-score-source.bin";
    if (g_songs >= 0) return;
    g_songs = 0;
    const int fd = sceKernelOpen(ORB_HOME "/songs", 0x20000, 0);
    if (fd < 0) return;
    for (int got; (got = sceKernelGetdents(fd, names, sizeof(names))) > 0;)
        for (int at = 0; at + 8 < got;) {
            const int step = *(uint16_t *)(names + at + 4), id = *(uint8_t *)(names + at + 7) - (int)sizeof(ending) + 1;
            const char *name = names + at + 8;
            at += step ? step : got;
            if (id != 37 || memcmp(name + id, ending, sizeof(ending) - 1) || g_songs == SONGS) continue;
            struct own_song *s = &g_song[g_songs];
            memcpy(s->level, name, 37), s->level[37] = 0;
            if (own_level(s->level) && read_hash(s)) g_songs++;
        }
    sceKernelClose(fd);
    bs_log("%d songs for multiplayer", g_songs);
}
static const struct own_song *song_of(const char *level, const char *hash) {
    for (int i = 0; i < g_songs; i++) if (level ? !strcmp(g_song[i].level, level) : !strcmp(g_song[i].hash, hash)) return &g_song[i];
    return NULL;
}
static bool songs_on(void) { return ours() && custom.now; }
// The ID for the other players, and the one here. Every other ID stays as it is.
static void *outside(void *id) {
    char level[80];
    const struct own_song *s = songs_on() && ascii(id, level, sizeof(level)) ? song_of(level, NULL) : NULL;
    if (!s) return id;
    snprintf(level, sizeof(level), CUSTOM "%s", s->hash);
    return text(level);
}
static void *inside(void *id) {
    char level[80], hash[HASH + 1];
    const struct own_song *s = songs_on() && ascii(id, level, sizeof(level)) && hash_of_id(hash, level) ? song_of(NULL, hash) : NULL;
    return s ? text(s->level) : id;
}

static void (*o_pack)(void *, void *, BsMethod *), (*o_unpack)(void *, void *, BsMethod *);
static void hk_pack(void *self, void *writer, BsMethod *method) {
    void *id = BS_FIELD(void *, self, f_key_level), *other = outside(id);
    if (other != id) BS_SET(self, f_key_level, other);
    o_pack(self, writer, method);
    if (other != id) BS_SET(self, f_key_level, id);
}
static void hk_unpack(void *self, void *reader, BsMethod *method) {
    o_unpack(self, reader, method);
    void *id = BS_FIELD(void *, self, f_key_level), *own = inside(id);
    if (own != id) BS_SET(self, f_key_level, own);
}
static void (*o_asked)(void *, void *, void *, BsMethod *), (*o_heard)(void *, void *, void *, int, BsMethod *), (*o_answer)(void *, void *, int, BsMethod *);
static void hk_asked(void *self, void *user, void *level, BsMethod *method) { o_asked(self, user, inside(level), method); }
static void hk_heard(void *self, void *user, void *level, int status, BsMethod *method) { o_heard(self, user, inside(level), status, method); }
static void hk_answer(void *self, void *level, int status, BsMethod *method) { o_answer(self, outside(level), status, method); }
static void (*o_failed)(void *, void *, BsMethod *), (*o_loaded)(void *, void *, BsMethod *);
static void hk_failed(void *self, void *level, BsMethod *method) { o_failed(self, outside(level), method); }
static void hk_loaded(void *self, void *level, BsMethod *method) { o_loaded(self, outside(level), method); }

// ---- Whether a song can be played here. Only for songs that are not the game's own.
static void *g_model;  // The game's list of all songs.
static void *(*o_level)(void *, void *, BsMethod *);
static bool needs_nothing(const char *level) {  // What Noodle Extensions and the like do in a room with several players is not known yet.
    const struct details *d = details_of(level);
    for (int i = 0; d && i < d->lines; i++) if (d->line[i].kind == REQUIREMENT && strcmp(d->line[i].text, "Chroma")) return false;
    return true;
}
static void *(*o_entitled)(void *, void *, BsMethod *);
static void *hk_entitled(void *self, void *id, BsMethod *method) {
    enum { NOT_OWNED = 1, OK = 3 };
    char level[80], hash[HASH + 1];
    if (!ours() || !ascii(id, level, sizeof(level)) || (!own_level(level) && !hash_of_id(hash, level))) return o_entitled(self, id, method);
    void *model = BS_FIELD(void *, self, f_checker_model);
    const struct own_song *s = songs_on() ? song_of(level, NULL) : NULL;
    int answer = s && model && o_level(model, id, m_level_of) && needs_nothing(level) ? OK : NOT_OWNED;
    void *task = done(m_entitled, &answer);
    return task ? task : o_entitled(self, id, method);
}

// ---- A song that others have picked and that is not here: the game shows its name and that you don't have it.
static struct { struct picked song; void *level; uint32_t handle; } g_other[OTHERS];
static int g_others;
static void remember(const struct picked *p) {
    int i = 0;
    while (i < OTHERS && strcmp(g_other[i].song.hash, p->hash)) i++;
    if (i < OTHERS && g_other[i].song.name[0]) return;  // Known already.
    if (i == OTHERS) i = g_others++ % OTHERS;
    if (g_other[i].handle) il2cpp_gchandle_free(g_other[i].handle);
    g_other[i].song = *p, g_other[i].level = NULL, g_other[i].handle = 0;
}
static void *stand_in(const char *id, const char *hash) {
    int i = 0;
    while (i < OTHERS && strcmp(g_other[i].song.hash, hash)) i++;
    if (i == OTHERS) {
        struct picked unknown = { 0 };
        strcpy(unknown.hash, hash), remember(&unknown);
        for (i = 0; i < OTHERS && strcmp(g_other[i].song.hash, hash);) i++;
        if (i == OTHERS) return NULL;
    }
    if (g_other[i].level) return g_other[i].level;
    const struct picked *p = &g_other[i].song;
    static void *cover, *nothing;  // The picture that the game shows while one loads; and no modes at all.
    if (!nothing) {
        void *field = il2cpp_class_get_field_from_name(k_level, "_beatmapBasicDatas"), *thrown = NULL;
        BsClass *type = field ? il2cpp_class_from_type(il2cpp_field_get_type(field)) : NULL;
        BsMethod *new = type ? il2cpp_class_get_method_from_name(type, ".ctor", 0) : NULL;
        void *made = new ? il2cpp_object_new(type) : NULL;
        if (made) il2cpp_runtime_invoke(new, made, NULL, &thrown);
        if (!made || thrown) return NULL;
        nothing = keep(made);
        void *bars = BS_CODE(m_all, void *, void *)(il2cpp_type_get_object(il2cpp_class_get_type(k_bar)), m_all);
        void *sprite = bars && BS_FIELD(uint64_t, bars, 0x18) ? BS_FIELD(void *, BS_FIELD(void *, bars, 0x20), f_cover) : NULL;
        if (bs_alive(sprite)) cover = keep(sprite);
    }
    void *media = il2cpp_object_new(k_media), *level = il2cpp_object_new(k_level), *mappers = il2cpp_array_new(k_string, p->mapper[0] ? 1 : 0), *lighters = il2cpp_array_new(k_string, 0), *thrown = NULL;
    if (!media || !level || !mappers || !lighters) return NULL;
    BS_CODE(m_media_new, void, void *, void *, void *)(media, bs_alive(cover) ? cover : NULL, NULL, m_media_new);
    if (p->mapper[0]) BS_SET(mappers, 0x20, text(p->mapper));
    char name[128];
    if (p->name[0]) strcpy(name, p->name); else snprintf(name, sizeof(name), "Custom song %.8s", hash);
    int version = 0, rating = 0;
    bool calculated = false;
    float bpm = p->bpm, duration = p->duration, zero = 0;
    void *with[17] = { &version, &calculated, text(id), text(name), text(p->sub), text(p->artist), mappers, lighters, &bpm, &zero, &zero, &zero, &zero, &duration, &rating, media, nothing };
    il2cpp_runtime_invoke(m_level_new, level, with, &thrown);
    if (thrown) return NULL;
    g_other[i].level = level, g_other[i].handle = il2cpp_gchandle_new(level, false);
    return level;
}
static void *hk_level(void *self, void *id, BsMethod *method) {
    g_model = self, BS_KEEP(g_model);
    void *level = o_level(self, id, method);
    char name[80], hash[HASH + 1];
    if (level || !g_inside || !songs_on() || !ascii(id, name, sizeof(name)) || !hash_of_id(hash, name)) return level;
    return stand_in(name, hash);
}

// ---- The song list in multiplayer: with the tab for custom songs, and with the pack of OrBeats when the room allows only some packs.
struct mask { uint64_t part[4]; };
static bool g_tab = true;  // As outside of multiplayer.
static struct mask mask_of(void *pack) { return ((struct mask (*)(void *, BsMethod *))*(void *const *)m_mask_of)(pack, m_mask_of); }
static bool custom_in(struct mask packs) {  // A room can be for the game's songs only. PC and Quest know it by this name.
    const struct mask it = mask_of(text("custom_levelpack_CustomLevels"));
    for (int i = 0; i < 4; i++) if ((packs.part[i] & it.part[i]) != it.part[i]) return false;
    return true;
}
static void (*o_lists)(void *, struct mask, void *, int, bool, bool, BsMethod *);
static void hk_lists(void *self, struct mask packs, void *pack, int category, bool hide, bool tab, BsMethod *method) {
    if (!g_inside) g_tab = tab;
    else if (songs_on() && g_songs > 0 && custom_in(packs)) {
        void *model = BS_FIELD(void *, self, f_list_model), *own = model ? BS_CODE(m_pack_of, void *, void *, void *)(model, text(g_song[0].level), m_pack_of) : NULL;
        if (own && BS_FIELD(void *, own, f_pack_id)) {
            const struct mask more = mask_of(BS_FIELD(void *, own, f_pack_id));
            for (int i = 0; i < 4; i++) packs.part[i] |= more.part[i];
        }
        tab = tab || g_tab;
    }
    o_lists(self, packs, pack, category, hide, tab, method);
}

// ---------------------------------------------------------------- messages

static uint8_t g_wait[3 * PART], g_mine[PART];
static struct out g_send = { g_wait, 0, sizeof(g_wait), false }, g_picked = { g_mine, 0, sizeof(g_mine), false };  // What goes out next; the song I picked.
static void *g_players;                    // The session that messages belong to.

static void pick(void *key) {
    static struct picked p;
    char level[80], mode[48];
    g_picked.n = 0, g_picked.full = false;
    const struct own_song *s = key && songs_on() && ascii(BS_FIELD(void *, key, f_key_level), level, sizeof(level)) ? song_of(level, NULL) : NULL;
    void *song = s && g_model ? o_level(g_model, BS_FIELD(void *, key, f_key_level), m_level_of) : NULL;
    if (!song || !ascii(BS_FIELD(void *, key, f_key_mode), mode, sizeof(mode))) return;
    memset(&p, 0, sizeof(p));
    strcpy(p.hash, s->hash), strcpy(p.mode, mode), p.difficulty = BS_FIELD(uint32_t, key, f_key_difficulty);
    utf8(BS_FIELD(void *, song, f_name), p.name, sizeof(p.name)), utf8(BS_FIELD(void *, song, f_sub), p.sub, sizeof(p.sub)), utf8(BS_FIELD(void *, song, f_artist), p.artist, sizeof(p.artist));
    void *mappers = BS_FIELD(void *, song, f_mappers);
    if (mappers && BS_FIELD(uint64_t, mappers, 0x18)) utf8(BS_FIELD(void *, mappers, 0x20), p.mapper, sizeof(p.mapper));
    p.bpm = BS_FIELD(float, song, f_bpm), p.duration = BS_FIELD(float, song, f_duration);
    const struct details *d = details_of(level);
    BS_CODE(m_keys, void *, void *)(song, m_keys);  // Fills the array.
    void *keys = BS_FIELD(void *, song, f_keys);
    bool own = false;
    const size_t step = keys ? (size_t)il2cpp_array_element_size(BS_FIELD(void *, keys, 0)) : 0;
    for (uint64_t i = 0; keys && i < BS_FIELD(uint64_t, keys, 0x18) && p.styles < STYLES; i++) {
        char *one = (char *)keys + 0x20 + step * i, name[48];
        void *of = BS_FIELD(void *, one, f_id_mode - 0x10);
        const uint32_t difficulty = BS_FIELD(uint32_t, one, f_id_difficulty - 0x10);
        if (!of || !ascii(BS_FIELD(void *, of, f_mode_name), name, sizeof(name)) || strcmp(name, mode)) continue;
        own |= difficulty == p.difficulty, p.style[p.styles++].difficulty = (uint8_t)difficulty;
    }
    if (!own && p.styles < STYLES) p.style[p.styles++].difficulty = (uint8_t)p.difficulty;  // The servers want at least this one.
    for (int i = 0; i < p.styles; i++) {
        const struct diff *of = diff_of(d, mode, p.style[i].difficulty);
        for (int k = 0; of && k < of->count; k++)
            if (d->line[of->first + k].kind == REQUIREMENT && p.style[i].needs < NEEDS) p.style[i].need[p.style[i].needs++] = d->line[of->first + k].text;
    }
    for (int i = 0; d && i < d->all_people && p.people < PEOPLE; i++) p.person[p.people].role = d->line[i].more, p.person[p.people++].name = d->line[i].text;
    write_picked(&g_picked, &p);
    if (g_picked.full) p.people = 0, g_picked.n = 0, g_picked.full = false, write_picked(&g_picked, &p);
    add_part(&g_send, &g_picked);
}

static void (*o_recommend)(void *, void *, BsMethod *), (*o_unpick)(void *, BsMethod *);
static void hk_recommend(void *self, void *key, BsMethod *method) { pick(key), o_recommend(self, key, method); }
static void hk_unpick(void *self, BsMethod *method) { pick(NULL), o_unpick(self, method); }

static void tell_who(void) {
    uint8_t room[200];
    struct out part = { room, 0, sizeof(room), false };
    write_player(&part, PLAYS_AS), add_part(&g_send, &part);
}
static void heard(const char *message, struct in *content) {
    static struct picked p;
    if (!strcmp(message, "MpBeatmapPacket")) { if (read_picked(content, &p) && !song_of(NULL, p.hash)) remember(&p); }
    else if (!strcmp(message, "GetMpPlayerData")) tell_who();
}
static void (*o_receive)(void *, void *, void *, int, BsMethod *);
static void hk_receive(void *self, void *from, void *reader, int how, BsMethod *method) {
    void *data = reader && self == g_players && songs_on() ? BS_FIELD(void *, reader, f_data) : NULL;
    if (data) {
        const int at = BS_FIELD(int, reader, f_position), end = BS_FIELD(int, reader, f_size);
        if (at >= 0 && end > at && (uint64_t)end <= BS_FIELD(uint64_t, data, 0x18)) each_message(&BS_FIELD(uint8_t, data, 0x20 + at), (size_t)(end - at), heard);
    }
    o_receive(self, from, reader, how, method);
}
static void (*o_flush)(void *, BsMethod *);
static void hk_flush(void *self, BsMethod *method) {
    void *writer = self == g_players && g_send.n ? BS_FIELD(void *, self, f_writer) : NULL;
    if (writer) {
        static const uint8_t head[3] = { 0, TO_ALL, 0 };
        const size_t first = BS_FIELD(int, writer, f_written) ? 0 : sizeof(head);
        void *bytes = il2cpp_array_new(k_byte, first + g_send.n);
        if (bytes) {
            memcpy(&BS_FIELD(uint8_t, bytes, 0x20), head, first), memcpy(&BS_FIELD(uint8_t, bytes, 0x20 + first), g_send.at, g_send.n);
            BS_CODE(m_put, void, void *, void *, int, int)(writer, bytes, 0, (int)(first + g_send.n), m_put);
        }
        g_send.n = 0;
    }
    o_flush(self, method);
}
static void (*o_begin)(void *, int, void *, BsMethod *), (*o_joined)(void *, void *, BsMethod *);
static void hk_begin(void *self, int type, void *players, BsMethod *method) {
    g_send.n = 0, g_picked.n = 0, g_players = ours() ? players : NULL, BS_KEEP(g_players);
    if (ours()) {
        // The last room's round must not count in this one.
        static const char *const over[] = { "finished_level", "was_active_at_level_start", "is_active" };
        for (int i = 0; i < 3; i++) BS_CODE(m_state, void, void *, void *, bool)(self, text(over[i]), false, m_state);
        BS_CODE(m_state, void, void *, void *, bool)(self, text("modded"), songs_on(), m_state);
    }
    o_begin(self, type, players, method);
}
static void hk_joined(void *self, void *player, BsMethod *method) {
    o_joined(self, player, method);
    if (g_players && songs_on()) tell_who(), add_part(&g_send, &g_picked);
}

// ---------------------------------------------------------------- the connection

static void (*o_open)(void *, bool, bool, bool, BsMethod *), (*o_leave)(void *, bool, bool, BsMethod *);
static void hk_open(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    void *status = BS_FIELD(void *, self, f_status), *config = status ? BS_FIELD(void *, status, f_config) : NULL;
    if (added && config && BS_FIELD(void *, config, 0) == k_config) {
        const int before = g_used;
        use_server(config), g_inside = true, g_said = false;
        if (ours()) find_songs();
        // The game asked PSN who plays when it started, or will not ask again. It gets a new answer now.
        void *unified = BS_FIELD(void *, self, f_unified), *model = (ours() || before != g_used) && unified ? BS_FIELD(void *, unified, f_gamelift) : NULL, *thrown = NULL;
        BsClass *type = model ? BS_FIELD(void *, model, 0) : NULL;
        BsMethod *ask = type ? il2cpp_class_get_method_from_name(type, "InitAuthenticationTokenProvider", 0) : NULL;
        void *field = type ? il2cpp_class_get_field_from_name(type, "_authenticationTokenProviderTask") : NULL;
        void *task = ask && field ? il2cpp_runtime_invoke(ask, model, NULL, &thrown) : NULL;
        if (task && !thrown) BS_SET(model, il2cpp_field_get_offset(field), task);
        else if (model) bs_log("the game does not take the name for this server");
    }
    o_open(self, first, added, enabling, method);
    if (!added || !ours() || (BS_FIELD(bool, self, f_provided) && BS_FIELD(void *, self, f_first_screen))) return;
    // The game crashes when a screen opens without anything to show. This is the one it shows while it asks the server.
    void *joining = BS_FIELD(void *, self, f_joining);
    bs_log("multiplayer opened without a first screen");
    if (bs_alive(joining)) BS_CODE(m_provide, void, void *, void *, void *, void *, void *, void *)(self, joining, NULL, NULL, NULL, NULL, m_provide);
}
static void hk_leave(void *self, bool removed, bool disabling, BsMethod *method) {
    o_leave(self, removed, disabling, method);
    if (removed) g_inside = false, g_players = NULL, g_send.n = 0, g_picked.n = 0;
}
static bool (*o_status_valid)(void *, BsMethod *), (*o_quick_valid)(void *, BsMethod *);
static bool hk_status_valid(void *self, BsMethod *method) { return g_new_status ? g_new_status = false : o_status_valid(self, method); }
static bool hk_quick_valid(void *self, BsMethod *method) { return g_new_quick ? g_new_quick = false : o_quick_valid(self, method); }
// Quick Play brings together only players who chose the same. PC and Quest offer all difficulties at once, and begin with that.
static void (*o_quick)(void *, void *, void *, BsMethod *), (*o_select)(void *, int, BsMethod *);
static void hk_quick(void *self, void *given, void *settings, BsMethod *method) {
    void *hard = BS_FIELD(void *, self, f_hard_list), *packs = BS_FIELD(void *, self, f_pack_list);
    static int stock_all = -1;
    if (hard && stock_all < 0) stock_all = BS_FIELD(bool, hard, f_hard_all);
    if (hard) BS_FIELD(bool, hard, f_hard_all) = ours() || stock_all;
    if (g_new_lists) {
        if (hard && BS_FIELD(void *, hard, f_hard_data)) {  // It was shown for another server.
            BS_FIELD(void *, hard, f_hard_data) = NULL;
            BS_CODE(m_hard_end, void, void *)(hard, m_hard_end), BS_CODE(m_hard_start, void, void *)(hard, m_hard_start);
        }
        if (packs) BS_SET(packs, f_pack_given, given ? BS_FIELD(void *, given, f_quick_packs) : NULL), BS_FIELD(bool, packs, f_pack_ready) = false;
        g_new_lists = false;
    }
    if (ours()) bs_log("Quick Play: the server %s which packs there are", given && BS_FIELD(void *, given, f_quick_packs) ? "says" : "does not say");
    o_quick(self, given, settings, method);
}
static void hk_select(void *self, int difficulties, BsMethod *method) { o_select(self, ours() && BS_FIELD(bool, self, f_hard_all) ? 31 : difficulties, method); }  // 31: all of them.
static void (*o_kind)(void *, int, BsMethod *);
static void hk_kind(void *self, int kind, BsMethod *method) { o_kind(self, ours() ? 0 : kind, method); }  // 0: over servers, 1: over PSN
static void (*o_trust)(void *, void *, void *, void *, BsMethod *);
static void hk_trust(void *self, void *at, void *certificate, void *chain, BsMethod *method) { if (!ours()) o_trust(self, at, certificate, chain, method); }  // It would have to be from Beat Games.
static void (*o_connect)(void *, BsMethod *);
static void hk_connect(void *self, BsMethod *method) {
    if (ours()) BS_FIELD(bool, self, f_ssl) = !g_server.plain, BS_FIELD(bool, self, f_validate) = false, bs_log("connecting to the room");
    o_connect(self, method);
}
// The version in the question for a room. The PS4 counts differently, so it says which protocol it speaks: a room throws out everyone who says another one.
// The compiler may have put the question's constructor into the function that asks, so the version is also replaced where the game reads it, and in the finished text.
static void *(*o_version)(BsMethod *);
static void *hk_version(BsMethod *method) {
    void *version = o_version(method);
    if (!ours() || !g_inside) return version;
    char own[32];
    if (!g_said) ascii(version, own, sizeof(own)), bs_log("this game calls itself %s, the server hears " PLAYS_AS, own[0] ? own : "nothing"), g_said = true;
    return text(PLAYS_AS);
}
static void (*o_content)(void *, void *, void *, void *, BsMethod *);
static void hk_content(void *self, void *content, void *encoding, void *kind, BsMethod *method) {
    static char was[4000], now[4000 + sizeof(PLAYS_AS)];
    char *version, *end;
    if (ours() && g_inside && ascii(content, was, sizeof(was)) && strstr(was, "\"service_environment\"") && (version = strstr(was, "\"version\":\"")) && (end = strchr(version += 11, '"'))) {
        // Quick Play finds only rooms with the very same choice, so the log says which one it was.
        const char *chosen = strstr(was, "\"beatmap_level_selection_mask\""), *rules = strstr(was, "\"gameplay_server_configuration\"");
        if (chosen) bs_log("songs: %.*s", (int)strcspn(chosen, "}"), chosen);
        if (rules) bs_log("rules: %.*s", (int)strcspn(rules, "}"), rules);
        *end = 0, bs_log("asking the server for a room, as %s", version);
        if (strcmp(version, PLAYS_AS)) *version = 0, snprintf(now, sizeof(now), "%s" PLAYS_AS "\"%s", was, end + 1), content = text(now);
    }
    o_content(self, content, encoding, kind, method);
}
struct songs_asked { uint64_t part[5]; };
struct room_asked { uint32_t part[6]; };
static void (*o_ask)(void *, void *, int, void *, struct songs_asked, struct room_asked, uint8_t, void *, void *, void *, void *, void *, void *, void *, BsMethod *);
static void hk_ask(void *self, void *version, int service, void *user, struct songs_asked songs, struct room_asked room, uint8_t platform, void *account, void *token, void *secret, void *code, void *times,
                   void *ticket, void *placement, BsMethod *method) {
    char own[32];
    if (ours()) {
        ascii(version, own, sizeof(own));
        if (strcmp(own, PLAYS_AS)) bs_log("the question for a room said %s", own[0] ? own : "nothing");
        version = text(PLAYS_AS);
    }
    o_ask(self, version, service, user, songs, room, platform, account, token, secret, code, times, ticket, placement, method);
}

// The way into a room, step by step, for the log. Without a Meta account there is no token of it, so the game must not wait for one.
static void *(*o_session)(void *, void *, void *, struct songs_asked, struct room_asked, void *, void *, void *, BsMethod *);
static void *hk_session(void *self, void *tokens, void *user, struct songs_asked songs, struct room_asked room, void *secret, void *code, void *cancel, BsMethod *method) {
    void *flag = BS_FIELD(void *, self, f_account_flag);
    if (ours()) {
        bs_log("looking for a room: %s", code && BS_FIELD(int, code, 0x10) ? "with a code" : secret && BS_FIELD(int, secret, 0x10) ? "a new one" : "any");
        if (flag && BS_FIELD(bool, flag, f_account_on)) BS_FIELD(bool, flag, f_account_on) = false, bs_log("no Meta account is asked for");
    }
    return o_session(self, tokens, user, songs, room, secret, code, cancel, method);
}
static void (*o_found)(void *, void *, void *, int, void *, void *, void *, struct songs_asked, struct room_asked, BsMethod *);
static void hk_found(void *self, void *player, void *host, int port, void *game, void *secret, void *code, struct songs_asked songs, struct room_asked room, BsMethod *method) {
    char at[80];
    if (ours()) ascii(host, at, sizeof(at)), bs_log("the server has a room at %s:%d", at, port);
    o_found(self, player, host, port, game, secret, code, songs, room, method);
}
static void (*o_failed_1)(void *, int, BsMethod *), (*o_failed_2)(void *, int, void *, BsMethod *), (*o_dialog)(void *, int, int, BsMethod *);
static void hk_failed_1(void *self, int reason, BsMethod *method) { if (ours()) bs_log("no connection, reason %d", reason); o_failed_1(self, reason, method); }
static void hk_failed_2(void *self, int reason, void *message, BsMethod *method) {
    char why[300];
    if (ours()) utf8(message, why, sizeof(why)), bs_log("no connection, reason %d: %s", reason, why);
    o_failed_2(self, reason, message, method);
}
static void hk_dialog(void *self, int type, int reason, BsMethod *method) { if (ours()) bs_log("the game shows connection error %d, way in %d", reason, type); o_dialog(self, type, reason, method); }

static bool start(void) {
    bool ok = bs_runtime_ready();
#define X(ret, name, args) ok = (il2cpp_##name = (ret (*) args)orb->runtime("il2cpp_" #name)) != NULL && ok;
    MORE_IL2CPP(X)
#undef X
#define X(id, cls, name) ok = (f_##id = bs_field(cls, name)) >= 0 && ok;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = (m_##id = bs_method(cls, name, argc)) != NULL && ok;
    METHODS(X)
#undef X
#define X(id, name) ok = (k_##id = bs_class(name)) != NULL && ok;
    CLASSES(X)
#undef X
    if (!ok) return false;
#define ON(id) (void *)hk_##id, (void **)&o_##id
    // Without one of these a room still works.
    (void)bs_hook("System.Net.Http.StringContent", ".ctor", 3, ON(content)),
    (void)bs_hook("GameLiftConnectionManager", "HandleConnectToServerSuccess", 8, ON(found)),
    (void)bs_hook(QUICK, "Setup", 2, ON(quick)),
    (void)bs_hook("BeatmapDifficultyDropdown", "SelectCellWithBeatmapDifficultyMask", 1, ON(select)),
    (void)bs_hook("ConnectionFailedException", ".ctor", 1, ON(failed_1)),
    (void)bs_hook("ConnectionFailedException", ".ctor", 2, ON(failed_2)),
    (void)bs_hook(MODE, "PresentConnectionErrorDialog", 2, ON(dialog)),
    (void)bs_hook("MultiplayerPsPlusFeatureNotifier", "OnEnable", 0, ON(notifier)),
    (void)bs_hook("MultiplayerPsPlusFeatureNotifier", "OnDisable", 0, ON(notifier_end)),
    (void)bs_hook("ClientCertificateValidator", "ValidateCertificateChainInternal", 3, ON(trust)),
    (void)bs_hook("MenuRpcManager", "ClearRecommendedBeatmap", 0, ON(unpick)),
    (void)bs_hook("MenuRpcManager", "InvokeSetIsEntitledToLevel", 3, ON(heard)),
    (void)bs_hook("MenuRpcManager", "LevelLoadError", 1, ON(failed)),
    (void)bs_hook("MenuRpcManager", "LevelLoadSuccess", 1, ON(loaded)),
    (void)bs_hook(LISTS, "Setup", 5, ON(lists));
    return bs_hook(MODE, "DidActivate", 3, ON(open)) &&
           bs_hook(MODE, "DidDeactivate", 2, ON(leave)) &&
           bs_hook("PS4PSPlusHelper", "GetPremiumStatusAsync", 1, ON(plus)) &&
           bs_hook("PS4OnlineServicesAvailabilityModel", "GetOnlineServicesAvailabilityAsync", 0, ON(online)) &&
           bs_hook("PS4PlatformUserModel", "GetUserInfo", 1, ON(user)) &&
           bs_hook("PlatformAuthenticationTokenProvider", "GetAuthenticationToken", 0, ON(token)) &&
           bs_hook("UnifiedNetworkPlayerModel", "SetActiveNetworkPlayerModelType", 1, ON(kind)) &&
           bs_hook("IgnoranceCore.IgnoranceClient", "Start", 0, ON(connect)) &&
           bs_hook("MultiplayerStatusModel", "IsAvailabilityTaskValid", 0, ON(status_valid)) &&
           bs_hook("QuickPlaySetupModel", "IsQuickPlaySetupTaskValid", 0, ON(quick_valid)) &&
           bs_hook("UnityEngine.Application", "get_version", 0, ON(version)) &&
           bs_hook(SESSIONS, "GetGameLiftPlayerSessionInfo", 7, ON(session)) &&
           bs_hook("BGNet.Core.GameLift.GetMultiplayerInstanceRequest", ".ctor", 13, ON(ask)) &&
           bs_hook("MultiplayerSessionManager", "StartSession", 2, ON(begin)) &&
           bs_hook("MultiplayerSessionManager", "HandlePlayerConnected", 1, ON(joined)) &&
           bs_hook("ConnectedPlayerManager", "HandleNetworkReceive", 3, ON(receive)) &&
           bs_hook("ConnectedPlayerManager", "FlushReliableQueue", 0, ON(flush)) &&
           bs_hook(KEY, "LiteNetLib.Utils.INetSerializable.Serialize", 1, ON(pack)) &&
           bs_hook(KEY, "LiteNetLib.Utils.INetSerializable.Deserialize", 1, ON(unpack)) &&
           bs_hook("MenuRpcManager", "RecommendBeatmap", 1, ON(recommend)) &&
           bs_hook("MenuRpcManager", "InvokeGetIsEntitledToLevel", 2, ON(asked)) &&
           bs_hook("MenuRpcManager", "SetIsEntitledToLevel", 2, ON(answer)) &&
           bs_hook("NetworkPlayerEntitlementChecker", "GetEntitlementStatus", 1, ON(entitled)) &&
           bs_hook("BeatmapLevelsModel", "GetBeatmapLevel", 1, ON(level));
}
ORB_MOD("BeatTogether", start, &where, &called, &custom)
