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
#include "orbeats_live.h"
#include "../songcore/details.h"
// What a chart requires is met when that mod runs, as in MultiplayerCore (MpEntitlementChecker and MpLevelLoader). Chroma only changes how a map looks.
static const struct orb_live *g_live;
static bool met(const char *need) {
    const unsigned mod = orb_map_mod(need);
    return !need[0] || mod == 4 || (g_live && g_live->works() & mod);
}
#include "packets.h"

ORB_CHOICE(where, "Server", 0, "BeatTogether", "Your own", "None: the game's own")
ORB_CHOICE(called, "Your name for the others", 0, "The one on your PS4", "Player and a number")
ORB_SWITCH(custom, "Custom songs", true)

enum { BEAT_TOGETHER, OWN_SERVER, STOCK, SONGS = 1000, OTHERS = 48, CHARTS = 40, NOT_OWNED = 1, NOT_LOADED, OK };  // The last three: the game's answers to "do you have this song?".
#define PLAYS_AS "1.40.8"  // The version for PC and Quest that speaks the same protocol as 2.04 for PS4. The servers know the protocols by these numbers, and a room turns away every other 1.40.
#define MODE "MultiplayerModeSelectionFlowCoordinator"
#define LISTS "LevelFilteringNavigationController"
#define KEY "BeatmapKeyNetSerializable"
#define SESSION_MANAGER "MultiplayerSessionManager"
#define PLAYER "ConnectedPlayerManager/ConnectedPlayer"
#define WANTS "wants_to_play_next_level"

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
    X(rating, "BeatmapLevel", "contentRating") X(modes, "BeatmapLevel", "_characteristicsCache") X(id_level, "BeatmapKey", "levelId") \
    X(loaded, "BeatmapLevelsModel", "_allLoadedBeatmapLevelsRepository") X(existing, "BeatmapLevelsModel", "_allExistingBeatmapLevelsRepository") X(by_id, "BeatmapLevelsRepository", "_idToBeatmapLevel") \
    X(user_id, PLAYER, "_userId") X(is_me, PLAYER, "_isMe") X(is_owner, PLAYER, "_isConnectionOwner") X(all_players, SESSION_MANAGER, "_connectedPlayers") X(owner, SESSION_MANAGER, "<connectionOwner>k__BackingField") \
    X(ticking, "MultiplayerPsPlusFeatureNotifier", "_coroutine") X(mode_name, "BeatmapCharacteristicSO", "_serializedName") X(cover, "LevelBar", "_defaultArtworkImage")
#define METHODS(X) \
    X(hard_start, "BeatmapDifficultyDropdown", "Start", 0) X(hard_end, "BeatmapDifficultyDropdown", "OnDestroy", 0) \
    X(plus, "PS4PSPlusHelper", "GetPremiumStatusAsync", 1) X(online, "PS4OnlineServicesAvailabilityModel", "GetOnlineServicesAvailabilityAsync", 0) X(provide, "HMUI.FlowCoordinator", "ProvideInitialViewControllers", 5) \
    X(user, "PS4PlatformUserModel", "GetUserInfo", 1) \
    X(token, "PlatformAuthenticationTokenProvider", "GetAuthenticationToken", 0) X(entitled, "NetworkPlayerEntitlementChecker", "GetEntitlementStatus", 1) \
    X(info_new, "UserInfo", ".ctor", 3) X(state, "MultiplayerSessionManager", "SetLocalPlayerState", 2) X(put, "LiteNetLib.Utils.NetDataWriter", "Put", 3) \
    X(has_state, PLAYER, "HasState", 1) X(i_have, SESSION_MANAGER, "LocalPlayerHasState", 1) X(basic_new, "BeatmapBasicData", ".ctor", 10) X(basic_add, "BeatmapLevel", "AddBeatmapBasicData", 3) \
    X(level_new, "BeatmapLevel", ".ctor", 17) X(keys, "BeatmapLevel", "GetBeatmapKeys", 0) X(media_new, "StaticPreviewMediaData", ".ctor", 2) \
    X(pack_of, "BeatmapLevelsModel", "GetLevelPackForLevelId", 1) X(level_of, "BeatmapLevelsModel", "GetBeatmapLevel", 1) X(mask_of, "SongPackMask", "op_Implicit", 1) X(all, "UnityEngine.Resources", "FindObjectsOfTypeAll", 1)
#define CLASSES(X) \
    X(config, "NetworkConfigSO") X(info, "UserInfo") X(byte, "System.Byte") X(string, "System.String") X(level, "BeatmapLevel") X(media, "StaticPreviewMediaData") X(bar, "LevelBar") X(basic, "BeatmapBasicData") X(mode, "BeatmapCharacteristicSO") X(checker, "NetworkPlayerEntitlementChecker") X(player, PLAYER)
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
static bool same(void *a, void *b) {  // Two strings of the game.
    const int n = a && b ? BS_FIELD(int, a, 0x10) : -1;
    return n >= 0 && n == BS_FIELD(int, b, 0x10) && !memcmp(&BS_FIELD(char, a, 0x14), &BS_FIELD(char, b, 0x14), 2 * (size_t)n);
}
// A method of a class that is only known at run time, like the game's lists. What it throws ends here.
static void *call_on(void *object, const char *name, int argc, void **with) {
    void *thrown = NULL;
    BsMethod *m = object ? il2cpp_class_get_method_from_name(BS_FIELD(BsClass *, object, 0), name, argc) : NULL;
    void *back = m ? il2cpp_runtime_invoke(m, object, with, &thrown) : NULL;
    if (!m || thrown) bs_log("%s did not work", name);
    return thrown ? NULL : back;
}
// All objects of a class, also the ones that wait in the game's files.
static void *all_of(BsClass *type) { return type ? BS_CODE(m_all, void *, void *)(il2cpp_type_get_object(il2cpp_class_get_type(type)), m_all) : NULL; }
static uint64_t count_of(void *array) { return array ? BS_FIELD(uint64_t, array, 0x18) : 0; }
#define ONE(array, i) BS_FIELD(void *, array, 0x20 + 8 * (size_t)(i))

// Which ways of the game have come by here since multiplayer was opened. The compiler can put a small function into the one that calls it, and then a hook never
// runs; only the PS4 shows that, so the log says it.
#define WAYS(X) X(LEVEL) X(UNPACK) X(ENTITLED) X(ANSWER) X(SELECTED) X(TICK) X(PLAY) X(FINISHED)
#define X(id) W_##id,
enum { WAYS(X) WAY_COUNT };
#undef X
static uint32_t g_ways;
#define CAME(id) (g_ways |= 1u << W_##id)
static void log_ways(void) {
    static const char *const names[] = {
#define X(id) #id,
        WAYS(X)
#undef X
    };
    char line[200] = "";
    for (int i = 0; i < WAY_COUNT; i++) if (!(g_ways >> i & 1)) strcat(line, " "), strcat(line, names[i]);
    bs_log("not used by the game this time:%s", line[0] ? line : " nothing"), g_ways = 0;
}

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
static void find_songs(void) {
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

// ---- Whether a song can be played here. Only for songs that are not the game's own.
static void *g_model;  // The game's list of all songs.
static void *(*o_level)(void *, void *, BsMethod *);
static void *songs_model(void) {
    if (g_model) return g_model;
    void *all = all_of(k_checker);
    for (uint64_t i = 0; i < count_of(all) && !g_model; i++) if (bs_alive(ONE(all, i))) g_model = BS_FIELD(void *, ONE(all, i), f_checker_model);
    if (g_model) BS_KEEP(g_model);
    return g_model;
}
// The modes and difficulties of a song, as the game has them.
static struct chart { char mode[48]; int difficulty; } g_chart[CHARTS];
static int charts_of(void *song) {
    int n = 0;
    BS_CODE(m_keys, void *, void *)(song, m_keys);  // Fills the array.
    void *keys = BS_FIELD(void *, song, f_keys);
    const size_t step = keys ? (size_t)il2cpp_array_element_size(BS_FIELD(void *, keys, 0)) : 0;
    for (uint64_t i = 0; i < count_of(keys) && n < CHARTS; i++) {
        char *one = (char *)keys + 0x20 + step * i;
        void *mode = BS_FIELD(void *, one, f_id_mode - 0x10);
        if (mode && ascii(BS_FIELD(void *, mode, f_mode_name), g_chart[n].mode, sizeof(g_chart[n].mode))) g_chart[n++].difficulty = BS_FIELD(int, one, f_id_difficulty - 0x10);
    }
    return n;
}
static bool all_met(const char *level, const struct chart *c) {
    const struct details *d = details_of(level);
    const struct diff *of = diff_of(d, c->mode, c->difficulty);
    for (int k = 0; of && k < of->count; k++) if (d->line[of->first + k].kind == REQUIREMENT && !met(d->line[of->first + k].text)) return false;
    return true;
}
// NULL instead of a chart: whether any of them can be played. A song can come up before the room has decided on one.
static bool can_play(const char *level, const struct chart *which) {
    void *model = songs_on() && song_of(level, NULL) ? songs_model() : NULL, *song = model ? o_level(model, text(level), m_level_of) : NULL;
    for (int i = song ? charts_of(song) : 0; i--;)
        if ((!which || (which->difficulty == g_chart[i].difficulty && !strcmp(which->mode, g_chart[i].mode))) && all_met(level, &g_chart[i])) return true;
    return false;
}
static struct { char level[80]; struct chart chart; } g_room;  // What the room is going to play.

// ---- A song that others have picked and that is not here. The game takes it for granted that it has every song of a room, and crashes without one. So there is
// always something under that ID: name and length from the player who picked it, and the way in for players who only watch.
static struct other { char id[80]; struct picked song; void *level; uint32_t handle; unsigned used; bool listed; } g_other[OTHERS];
static struct other *other_of(const char *id) {
    for (int i = 0; id[0] && i < OTHERS; i++) if (!strcmp(g_other[i].id, id)) return &g_other[i];
    return NULL;
}
// The hooks may not see every question for a song, so it is in the game's own list as long as multiplayer is open.
static void list_song(struct other *o, bool on) {
    void *model = songs_model(), *id = text(o->id), *with[2] = { id, o->level }, *last = NULL;
    if (!model || on == o->listed || (!on && o_level(model, id, m_level_of) != o->level)) return;
    const int repositories[2] = { f_loaded, f_existing };
    for (int i = 0; i < 2; i++) {
        void *from = BS_FIELD(void *, model, repositories[i]), *songs = from ? BS_FIELD(void *, from, f_by_id) : NULL;
        if (songs && songs != last) call_on(songs, on ? "set_Item" : "Remove", on ? 2 : 1, with);
        last = songs;
    }
    o->listed = on;
}
static void forget(struct other *o) {
    if (o->listed) list_song(o, false);
    if (o->handle) il2cpp_gchandle_free(o->handle);
    o->level = NULL, o->handle = 0, o->listed = false;
}
static void forget_all(void) { for (int i = 0; i < OTHERS; i++) forget(&g_other[i]), memset(&g_other[i], 0, sizeof(g_other[i])); }
static struct other *place(const char *id) {  // Its own, or that of the song that has not come up for the longest time.
    static unsigned clock;
    struct other *o = other_of(id);
    if (!o) {
        o = &g_other[0];
        for (int i = 1; i < OTHERS; i++) if (g_other[i].used < o->used) o = &g_other[i];
        forget(o), memset(o, 0, sizeof(*o)), snprintf(o->id, sizeof(o->id), "%s", id);
    }
    return o->used = ++clock, o;
}
static void *new_level(const char *id, const struct picked *p, const char *note) {
    static void *cover;  // The picture that the game shows while one loads.
    void *field = il2cpp_class_get_field_from_name(k_level, "_beatmapBasicDatas"), *thrown = NULL;
    BsClass *type = field ? il2cpp_class_from_type(il2cpp_field_get_type(field)) : NULL;
    BsMethod *new = type ? il2cpp_class_get_method_from_name(type, ".ctor", 0) : NULL;
    void *no_charts = new ? il2cpp_object_new(type) : NULL;
    if (no_charts) il2cpp_runtime_invoke(new, no_charts, NULL, &thrown);
    if (!no_charts || thrown) return bs_log("no list for the charts of a song that is not here"), NULL;
    if (!cover) {
        void *bars = all_of(k_bar), *sprite = count_of(bars) && ONE(bars, 0) ? BS_FIELD(void *, ONE(bars, 0), f_cover) : NULL;
        if (bs_alive(sprite)) cover = keep(sprite);
    }
    void *media = il2cpp_object_new(k_media), *level = il2cpp_object_new(k_level), *mappers = il2cpp_array_new(k_string, p->mapper[0] ? 1 : 0), *lighters = il2cpp_array_new(k_string, 0);
    if (!media || !level || !mappers || !lighters) return NULL;
    BS_CODE(m_media_new, void, void *, void *, void *)(media, bs_alive(cover) ? cover : NULL, NULL, m_media_new);
    if (p->mapper[0]) BS_SET(mappers, 0x20, text(p->mapper));
    char name[128], hash[HASH + 1];
    if (p->name[0]) strcpy(name, p->name);
    else if (hash_of_id(hash, id)) snprintf(name, sizeof(name), "Custom song %.8s", hash);
    else snprintf(name, sizeof(name), "Song %.60s", id);
    int version = -1, rating = 1;  // 1: for everyone
    bool calculated = false;
    float bpm = p->bpm, duration = p->duration, zero = 0;
    void *with[17] = { &version, &calculated, text(id), text(name), text(note), text(p->artist), mappers, lighters, &bpm, &zero, &zero, &zero, &zero, &duration, &rating, media, no_charts };
    il2cpp_runtime_invoke(m_level_new, level, with, &thrown);
    return thrown ? bs_log("no stand-in for a song that is not here"), NULL : level;
}
static void *stand_in(const char *id) {
    struct other *o = place(id);
    if (o->level) return o->level;
    char hash[HASH + 1];
    for (int i = 0; !o->song.name[0] && hash_of_id(hash, id) && i < OTHERS; i++) if (g_other[i].song.name[0] && !strcmp(g_other[i].song.hash, hash)) o->song = g_other[i].song;
    if ((o->level = new_level(id, &o->song, "(not on this PS4)"))) o->handle = il2cpp_gchandle_new(o->level, false);
    return o->level;
}
// An empty chart. The game asks every song of a room for the chart that was picked, also when it only shows the song.
static bool add_chart(void *level, void *mode, int difficulty) {
    struct { void *name; } nowhere = { text("") };
    float speed = 0, offset = 0;
    int none = 0;
    void *thrown = NULL, *chart = il2cpp_object_new(k_basic), *with[10] = { &speed, &offset, &nowhere, NULL, &none, &none, &none, &none, BS_FIELD(void *, level, f_mappers), il2cpp_array_new(k_string, 0) };
    if (chart) il2cpp_runtime_invoke(m_basic_new, chart, with, &thrown);
    if (!chart || thrown) return bs_log("no empty chart"), false;
    void *add[3] = { mode, &difficulty, chart };
    il2cpp_runtime_invoke(m_basic_add, level, add, &thrown);
    BS_FIELD(void *, level, f_keys) = BS_FIELD(void *, level, f_modes) = NULL;  // The game counts them again.
    if (thrown) bs_log("the empty chart does not go into the song");
    return !thrown;
}
static bool has_chart(void *level, const char *mode, int difficulty) {
    for (int i = charts_of(level); i--;) if (g_chart[i].difficulty == difficulty && !strcmp(g_chart[i].mode, mode)) return true;
    return false;
}
// Every ID that comes from the others passes here before the game sees it.
static void know(void *id) {
    char name[80];
    void *model = ours() && g_inside && ascii(id, name, sizeof(name)) && !own_level(name) ? songs_model() : NULL;
    if (!model) return;
    struct other *o = other_of(name);
    if (o_level(model, id, m_level_of)) { if (o) place(name); return; }
    if (stand_in(name)) o = other_of(name), o->listed = false, list_song(o, true);  // Again, if the game has made its list anew.
}
// And with the chart that somebody picked.
static void know_chart(void *id, void *mode, int difficulty) {
    char name[80], wanted[48];
    know(id);
    struct other *o = ours() && g_inside && ascii(id, name, sizeof(name)) ? other_of(name) : NULL;
    if (!o || !o->level || !ascii(mode, wanted, sizeof(wanted)) || has_chart(o->level, wanted, difficulty)) return;
    void *modes = all_of(k_mode);
    for (uint64_t i = 0; i < count_of(modes); i++) if (bs_alive(ONE(modes, i)) && same(BS_FIELD(void *, ONE(modes, i), f_mode_name), mode)) { add_chart(o->level, ONE(modes, i), difficulty); break; }
}
static void remember(const struct picked *p) {
    char id[80];
    snprintf(id, sizeof(id), CUSTOM "%s", p->hash);
    struct other *o = place(id);
    void *nameless = o->song.name[0] ? NULL : o->level;
    if (!o->song.name[0]) forget(o), o->song = *p;
    know(text(id));
    if (nameless && o->level && o->level != nameless) BS_SET(o->level, f_basic, BS_FIELD(void *, nameless, f_basic)), BS_FIELD(void *, o->level, f_keys) = BS_FIELD(void *, o->level, f_modes) = NULL;  // The charts stay.
}
static void *hk_level(void *self, void *id, BsMethod *method) {
    CAME(LEVEL), g_model = self, BS_KEEP(g_model);
    void *level = o_level(self, id, method);
    char name[80], hash[HASH + 1];
    if (level || !g_inside || !ours() || !ascii(id, name, sizeof(name)) || (!other_of(name) && !hash_of_id(hash, name))) return level;
    return stand_in(name);
}

#include "fetch.h"

// ---- "Do you have this song?"
static struct { uint64_t who; int status; } g_known[512];  // What the others have answered, and the game itself about its own songs.
static uint64_t mark(const char *user, const char *level) {
    uint64_t sum = 14695981039346656037ull;
    level = here(level);  // A song can have come since.
    for (; *user; user++) sum = (sum ^ (uint8_t)*user) * 1099511628211ull;
    for (sum *= 31; *level; level++) sum = (sum ^ (uint8_t)*level) * 1099511628211ull;
    return sum;
}
static int status_of(const char *user, const char *level) {
    const uint64_t who = mark(user, level);
    for (int i = 0; i < 512; i++) if (g_known[i].who == who) return g_known[i].status;
    return 0;
}
static void note_status(const char *user, const char *level, int status) {
    static unsigned next;
    const uint64_t who = mark(user, level);
    int i = 0;
    while (i < 512 && g_known[i].who != who) i++;
    if (i == 512) i = (int)(next++ % 512);
    g_known[i].who = who, g_known[i].status = status;
}
static int answer_for(const char *level, int status) {
    char hash[HASH + 1];
    level = here(level);
    if (!own_level(level) && !hash_of_id(hash, level) && !other_of(level)) return status;  // The game knows its own songs best.
    const struct chart *chart = !strcmp(g_room.level, level) ? &g_room.chart : NULL;
    return can_play(level, chart) ? OK : can_fetch(level, chart) ? NOT_LOADED : NOT_OWNED;
}
static void *(*o_entitled)(void *, void *, BsMethod *);
static void *hk_entitled(void *self, void *id, BsMethod *method) {
    char level[80];
    CAME(ENTITLED);
    int answer = ours() && ascii(id, level, sizeof(level)) ? answer_for(level, -1) : -1;
    void *task = answer < 0 ? NULL : done(m_entitled, &answer);
    return task ? task : o_entitled(self, id, method);
}

// Quick Play is with strangers, and a song that one player can't play holds up everyone. When it can't be downloaded in time either, the PS4 only watches that song and
// takes part again in the next one. In a room of friends the game says who doesn't have the song, so that they can take another one.
static bool g_public, g_missing, g_sits;  // A room of strangers; its song is not here; the player would like to play.
static void *g_session;
static void (*o_state)(void *, void *, bool, BsMethod *);
static void sit(bool out) {
    if (out == g_missing || !g_session) return;
    void *name = text(WANTS);
    g_missing = out;
    if (out ? !BS_CODE(m_i_have, bool, void *, void *)(g_session, name, m_i_have) : !g_sits) return;  // The player only watches anyway.
    g_sits = out, o_state(g_session, name, !out, m_state);
    bs_log(out ? "the room plays a song that is not here: only watching" : "taking part again");
}
static void hk_state(void *self, void *name, bool on, BsMethod *method) {
    char state[40];
    if (self == g_session && g_missing && ascii(name, state, sizeof(state)) && !strcmp(state, WANTS)) g_sits = on, on = false;  // From the next song on.
    o_state(self, name, on, method);
}

static void (*o_pack)(void *, void *, BsMethod *), (*o_unpack)(void *, void *, BsMethod *);
static void hk_pack(void *self, void *writer, BsMethod *method) {
    void *id = BS_FIELD(void *, self, f_key_level), *other = outside(id);
    if (other != id) BS_SET(self, f_key_level, other);
    o_pack(self, writer, method);
    if (other != id) BS_SET(self, f_key_level, id);
}
static void hk_unpack(void *self, void *reader, BsMethod *method) {
    CAME(UNPACK), o_unpack(self, reader, method);
    void *id = BS_FIELD(void *, self, f_key_level), *own = inside(id);
    if (own != id) BS_SET(self, f_key_level, own);
    know_chart(own, BS_FIELD(void *, self, f_key_mode), BS_FIELD(int, self, f_key_difficulty));
}
static void *g_rpc;  // Where the game's questions and answers for a room go out.
static void (*o_asked)(void *, void *, void *, BsMethod *), (*o_heard)(void *, void *, void *, int, BsMethod *), (*o_answer)(void *, void *, int, BsMethod *);
static void hk_asked(void *self, void *user, void *level, BsMethod *method) { g_rpc = self, BS_KEEP(g_rpc), level = inside(level), know(level), o_asked(self, user, level, method); }
static void hk_heard(void *self, void *user, void *level, int status, BsMethod *method) {
    char who[80], what[80];
    level = inside(level);
    if (ours() && ascii(user, who, sizeof(who)) && ascii(level, what, sizeof(what))) note_status(who, what, status);
    o_heard(self, user, level, status, method);
}
static void hk_answer(void *self, void *level, int status, BsMethod *method) {
    char what[80];
    CAME(ANSWER);
    if (ours() && ascii(level, what, sizeof(what))) {
        note_status("", what, status = answer_for(what, status));
        if (g_public && !strcmp(here(what), g_room.level)) sit(status == NOT_OWNED);
    }
    o_answer(self, outside(level), status, method);
}
static void (*o_failed)(void *, void *, BsMethod *), (*o_loaded)(void *, void *, BsMethod *);
static void hk_failed(void *self, void *level, BsMethod *method) { o_failed(self, outside(level), method); }
static void hk_loaded(void *self, void *level, BsMethod *method) { o_loaded(self, outside(level), method); }
static void (*o_selected)(void *, void *, void *, BsMethod *), (*o_cleared)(void *, void *, BsMethod *);
static void hk_selected(void *self, void *user, void *key, BsMethod *method) {
    CAME(SELECTED), g_rpc = self, BS_KEEP(g_rpc);
    if (ours() && key && ascii(BS_FIELD(void *, key, f_key_level), g_room.level, sizeof(g_room.level))) {
        ascii(BS_FIELD(void *, key, f_key_mode), g_room.chart.mode, sizeof(g_room.chart.mode)), g_room.chart.difficulty = BS_FIELD(int, key, f_key_difficulty);
        const int before = status_of("", g_room.level), status = answer_for(g_room.level, before ? before : OK);
        sit(status == NOT_LOADED ? !fetch(g_room.level, &g_room.chart) && g_public : g_public && status != OK);
    }
    o_selected(self, user, key, method);
}
static void hk_cleared(void *self, void *user, BsMethod *method) { g_room.level[0] = 0, sit(false), o_cleared(self, user, method); }

// ---- The song list in multiplayer: with the tab for custom songs, and with the pack of OrBeats when the room allows only some packs.
struct mask { uint64_t part[4]; };
static bool g_tab = true;  // As outside of multiplayer.
static struct mask mask_of(void *pack) { return ((struct mask (*)(void *, BsMethod *))*(void *const *)m_mask_of)(pack, m_mask_of); }
static bool custom_in(struct mask packs) {  // A room can be for the game's songs only. PC and Quest know it by this name.
    const struct mask it = mask_of(text("custom_levelpack_CustomLevels"));
    for (int i = 0; i < 4; i++) if ((packs.part[i] & it.part[i]) != it.part[i]) return false;
    return true;
}
enum { OWN_SONGS = 2 };  // SelectLevelCategoryViewController.LevelCategory.CustomSongs
static bool has_own_tab(void *tabs) { for (int i = 0; tabs && i < BS_FIELD(int, tabs, 0x18); i++) if (BS_FIELD(int, tabs, 0x20 + 4 * i) == OWN_SONGS) return true; return false; }
static void add_own_tab(void *self, int category) {  // Seen on a PS4: the room allows them, but the game shows no tab.
    static bool looked;
    static int f_enabled = -1, f_view = -1;
    static BsMethod *m_setup;
    if (!looked) looked = true, f_enabled = bs_field(LISTS, "_enabledLevelCategories"), f_view = bs_field(LISTS, "_selectLevelCategoryViewController"), m_setup = bs_method("SelectLevelCategoryViewController", "Setup", 2);
    void *tabs = f_enabled >= 0 ? BS_FIELD(void *, self, f_enabled) : NULL, *view = f_view >= 0 ? BS_FIELD(void *, self, f_view) : NULL;
    const int n = tabs ? BS_FIELD(int, tabs, 0x18) : 0;
    if (has_own_tab(tabs)) { bs_log("the tab for your songs is there"); return; }
    BsClass *k = bs_class("SelectLevelCategoryViewController/LevelCategory");
    if (n < 1 || n > 16 || !view || !m_setup || !k) { bs_log("NOT FOUND what the tab for your songs needs"); return; }
    void *more = il2cpp_array_new(k, (uintptr_t)n + 1);
    for (int i = 0; i <= n; i++) BS_FIELD(int, more, 0x20 + 4 * i) = i == 1 ? OWN_SONGS : BS_FIELD(int, tabs, 0x20 + 4 * (i > 1 ? i - 1 : i));  // The second one, as in Solo.
    BS_SET(self, f_enabled, more);
    BS_CODE(m_setup, void, void *, int, void *)(view, category, more, m_setup);
    bs_log("the game left out the tab for your songs: added");
}
static void (*o_lists)(void *, struct mask, void *, int, bool, bool, BsMethod *);
static void hk_lists(void *self, struct mask packs, void *pack, int category, bool hide, bool tab, BsMethod *method) {
    const bool room = g_inside && ours(), own_songs = room && songs_on() && g_songs > 0, allowed = room && custom_in(packs);
    if (room) bs_log("songs to choose from: %d of your own, this room %s them, tab outside of rooms: %s", own_songs ? g_songs : 0, allowed ? "allows" : "does not allow", g_tab ? "yes" : "no");
    if (!g_inside) g_tab = tab;
    else if (own_songs && allowed) {
        void *model = BS_FIELD(void *, self, f_list_model), *own = model ? BS_CODE(m_pack_of, void *, void *, void *)(model, text(g_song[0].level), m_pack_of) : NULL;
        if (own && BS_FIELD(void *, own, f_pack_id)) {
            const struct mask more = mask_of(BS_FIELD(void *, own, f_pack_id));
            for (int i = 0; i < 4; i++) packs.part[i] |= more.part[i];
        }
        tab = tab || g_tab;
    }
    o_lists(self, packs, pack, category, hide, tab, method);
    if (own_songs && allowed && tab) add_own_tab(self, category);
}

#include "play.h"

// ---------------------------------------------------------------- messages

static uint8_t g_wait[3 * PART], g_mine[PART];
static struct out g_send = { g_wait, 0, sizeof(g_wait), false }, g_picked = { g_mine, 0, sizeof(g_mine), false };  // What goes out next; the song I picked.
static void *g_players;                    // The session that messages belong to.

static void pick(void *key) {
    static struct picked p;
    char level[80], mode[48];
    g_picked.n = 0, g_picked.full = false;
    const struct own_song *s = key && songs_on() && ascii(BS_FIELD(void *, key, f_key_level), level, sizeof(level)) ? song_of(level, NULL) : NULL;
    void *song = s && songs_model() ? o_level(g_model, BS_FIELD(void *, key, f_key_level), m_level_of) : NULL;
    if (!song || !ascii(BS_FIELD(void *, key, f_key_mode), mode, sizeof(mode))) return;
    memset(&p, 0, sizeof(p));
    strcpy(p.hash, s->hash), strcpy(p.mode, mode), p.difficulty = BS_FIELD(uint32_t, key, f_key_difficulty);
    utf8(BS_FIELD(void *, song, f_name), p.name, sizeof(p.name)), utf8(BS_FIELD(void *, song, f_sub), p.sub, sizeof(p.sub)), utf8(BS_FIELD(void *, song, f_artist), p.artist, sizeof(p.artist));
    void *mappers = BS_FIELD(void *, song, f_mappers);
    if (mappers && BS_FIELD(uint64_t, mappers, 0x18)) utf8(BS_FIELD(void *, mappers, 0x20), p.mapper, sizeof(p.mapper));
    p.bpm = BS_FIELD(float, song, f_bpm), p.duration = BS_FIELD(float, song, f_duration);
    const struct details *d = details_of(level);
    bool own = false;
    for (int i = 0, n = charts_of(song); i < n && p.styles < STYLES; i++)
        if (!strcmp(g_chart[i].mode, mode)) own |= g_chart[i].difficulty == (int)p.difficulty, p.style[p.styles++].difficulty = (uint8_t)g_chart[i].difficulty;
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
static void heard(const char *message, struct in *content, bool server) {
    static struct picked p;
    if (!strcmp(message, "MpBeatmapPacket")) { if (read_picked(content, &p) && (!songs_on() || !song_of(NULL, p.hash))) remember(&p); }
    else if (!strcmp(message, "GetMpPlayerData") && songs_on()) tell_who();
    else if (server && !strcmp(message, "MpNodePoseSyncStatePacket")) hear_rates(false, content);
    else if (server && !strcmp(message, "MpScoreSyncStatePacket")) hear_rates(true, content);
}
static void (*o_receive)(void *, void *, void *, int, BsMethod *);
static void hk_receive(void *self, void *from, void *reader, int how, BsMethod *method) {
    void *data = reader && self == g_players ? BS_FIELD(void *, reader, f_data) : NULL;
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
    sit(false);
    g_send.n = 0, g_picked.n = 0, g_players = ours() ? players : NULL, BS_KEEP(g_players);
    g_session = ours() ? self : NULL, BS_KEEP(g_session), g_room.level[0] = g_started[0] = 0;
    memset(g_rate, 0, sizeof(g_rate)), memset(g_known, 0, sizeof(g_known));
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
        use_server(config), g_inside = true, g_said = false, g_model = NULL, g_ways = 0;
        if (ours()) find_songs(), find_new_songs();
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
    if (!removed || !g_inside) return;
    if (ours() && g_session) log_ways();
    sit(false), forget_all(), g_fetch[0] = 0, g_inside = g_public = false, g_players = g_session = NULL, g_send.n = 0, g_picked.n = 0;
}
static bool (*o_status_valid)(void *, BsMethod *), (*o_quick_valid)(void *, BsMethod *);
static bool hk_status_valid(void *self, BsMethod *method) { return g_new_status ? g_new_status = false : o_status_valid(self, method); }
static bool hk_quick_valid(void *self, BsMethod *method) { return ours() || g_new_quick ? g_new_quick = false : o_quick_valid(self, method); }  // Another server is asked every time.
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
    g_public = ours() && !(code && BS_FIELD(int, code, 0x10)) && !(secret && BS_FIELD(int, secret, 0x10));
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
    FIELDS(X) PLAY_FIELDS(X) CROWD_FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = (m_##id = bs_method(cls, name, argc)) != NULL && ok;
    METHODS(X) PLAY_METHODS(X) CROWD_METHODS(X)
#undef X
#define X(id, name) ok = (k_##id = bs_class(name)) != NULL && ok;
    CLASSES(X) PLAY_CLASSES(X) CROWD_CLASSES(X)
#undef X
    if (!ok) return false;
    g_maps = orb_from_other(ORB_MAPS_SYMBOL, ORB_MAPS_MARK), g_live = orb_from_other(ORB_LIVE_SYMBOL, ORB_LIVE_MARK);
    bs_log(g_maps ? "songs that are not here come from BeatSaver" : "songs that are not here are only watched: Song Downloader is not installed");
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
    (void)bs_hook(LISTS, "Setup", 5, ON(lists)),
    (void)bs_hook("MenuRpcManager", "InvokeSetSelectedBeatmap", 2, ON(selected)),
    (void)bs_hook("MenuRpcManager", "InvokeClearSelectedBeatmap", 1, ON(cleared)),
    (void)bs_hook(SESSION_MANAGER, "SetLocalPlayerState", 2, ON(state)),
    (void)bs_hook("MultiplayerLevelFinishedController", "HandleRpcLevelFinished", 2, ON(finished)),
    (void)bs_hook(LOBBY_STATE, "HandleMenuRpcManagerCancelledLevelStart", 1, ON(cancelled)),
    (void)bs_hook(LOBBY_FLOW, "HandleServerPlayerListViewControllerSelectSuggestedBeatmap", 1, ON(suggested)),
    (void)bs_hook(SETUP_VIEW, "SetPlayersMissingLevelText", 1, ON(missing)),
    (void)bs_hook("MultiplayerUnavailableReasonMethods", "TryGetMultiplayerUnavailableReason", 2, ON(unavailable)),
    (void)bs_hook("ConnectionFailedReasonMethods", "LocalizedKey", 1, ON(words)),
    (void)bs_hook("MultiplayerPlacementErrorCodeMethods", "ToConnectionFailedReason", 1, ON(reason)),
    (void)bs_hook("NetworkUtility", "GetHashedUserId", 2, ON(hashed)),
    (void)bs_hook(INTRO, "BindTimeline", 0, ON(bind_intro)),
    (void)bs_hook(INTRO, "PlayIntroAnimation", 2, ON(intro)),
    (void)bs_hook(INTRO, "TransitionToAfterIntroAnimationState", 0, ON(skip_intro)),
    (void)bs_hook("MultiplayerOutroAnimationController", "BindOutroTimeline", 0, ON(bind_outro)),
    (void)bs_hook("MultiplayerOutroAnimationController", "BindRingsAndAudio", 4, ON(rings)),
    (void)bs_hook("MultiplayerResultsPyramidView", "SetupResults", 3, ON(pyramid)),
    (void)bs_hook(RING, "Resize", 0, ON(ring)),
    (void)bs_hook("CreateServerFormController", "Setup", 2, ON(create)),
    (void)bs_hook("CreateServerFormController", "get_formData", 0, ON(form)),
    (void)bs_hook("MultiplayerLobbyController", "ActivateMultiplayerLobby", 0, ON(lobby)),
    (void)bs_hook(DIFF_TEXT, "AnimateScoreDiff", 1, ON(diff)),
    (void)bs_hook(POSE_LIMIT, "RestrictPose", 7, ON(pose));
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
           bs_hook("BeatmapLevelsModel", "GetBeatmapLevel", 1, ON(level)) &&
           bs_hook(LOADER, "Tick", 0, ON(tick)) &&
           bs_hook("MenuTransitionsHelper", "StartMultiplayerLevel", 14, ON(play));
}
ORB_MOD("BeatTogether", start, &where, &called, &custom, &fetching)
