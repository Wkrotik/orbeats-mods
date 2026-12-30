// The way into a room, who plays, the IDs of songs on both sides, and the messages, read in the order in which the servers read them
// (BeatTogether.DedicatedServer, PacketSource.cs and MpBeatmapPacket.cs, MIT).
#define MOD_ID "beat-together"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/beat-together/mod.c"

#define LOCAL "bsd_additive_0123456789abcdef01234567"
#define HARD "bsd_additive_0123456789abcdef0123456a"
#define HASH_A "0123456789ABCDEF0123456789ABCDEF01234567"
#define HASH_B "FEDCBA9876543210FEDCBA9876543210FEDCBA98"
#define HASH_C "AAAABBBBCCCCDDDDEEEEFFFF0000111122223333"

// ---- The runtime, as far as this mod asks for more than others
struct task { const void *klass, *monitor; const char *type; union { int status; void *object; struct { uint8_t platform; void *user, *name, *token; } token; struct { bool error; void *notes; } loaded; } value; };
static const char *const TASKS[][2] = {
    { "GetUserInfo", "Task<UserInfo>" }, { "GetAuthenticationToken", "Task<AuthenticationToken>" }, { "GetPremiumStatusAsync", "Task<GetPremiumStatusResult>" },
    { "GetOnlineServicesAvailabilityAsync", "Task<OnlineServicesAvailability>" }, { "GetEntitlementStatus", "Task<EntitlementsStatus>" }, { "LoadBeatmapLevelDataAsync", "Task<LoadBeatmapLevelDataResult>" } };
static const struct game_method *as(BsMethod *m) { return m; }
static const char *run_name(BsMethod *m) { return as(m)->name; }
static uint32_t run_count(BsMethod *m) { return as(m)->argc; }
static const void *run_returns(BsMethod *m) { for (int i = 0; i < 6; i++) if (!strcmp(as(m)->name, TASKS[i][0])) return game_class(TASKS[i][1]); return NULL; }
static BsClass *run_class(const void *type) { return (BsClass *)type; }
static BsMethod *run_methods(BsClass *c, void **it) {
    static struct game_method each[3] = { { .name = ".ctor", .cls = "Func`1", .argc = 1 }, { .name = "get_Result", .argc = 0 }, { .name = ".ctor", .cls = "TResult", .argc = 1 } };
    const intptr_t i = (intptr_t)*it;
    assert(!strncmp(c, "Task<", 5));
    return *it = (void *)(i + 1), i < 3 ? &each[i] : NULL;
}
static const void *run_param(BsMethod *m, uint32_t i) { assert(!i); return as(m)->cls; }
// The game gives a method to the functions it calls only through an interface. A direct call leaves there what happened to be in the register.
#define ANYTHING ((BsMethod *)1)
static void *GAME_USER(void *model);
static bool no_tasks;
static void *g_asked_user;
static struct entry { void *of; char key[80]; void *value; } entries[200];  // What is in the game's lists by name.
static struct entry *entry(void *of, const char *key) { for (int i = 0; i < 200; i++) if (entries[i].of == of && !strcmp(entries[i].key, key)) return &entries[i]; return NULL; }
static void *still_loads;  // The game's own "still downloading".
static int still_said;
static int entries_of(void *of) { int n = 0; for (int i = 0; i < 200; i++) n += entries[i].of == of; return n; }
static void game_adds_chart(void *level, void *mode, int difficulty, void *data);
static void *run_invoke(BsMethod *m, void *self, void **with, void **thrown) {
    *thrown = NULL;
    if (!strcmp(as(m)->name, "set_Item")) {
        char key[80];
        strcpy(key, game_text(with[0])), assert(self && key[0] && with[1]);
        struct entry *e = entry(self, key);
        for (int i = 0; !e; i++) if (assert(i < 200), !entries[i].of) e = &entries[i];
        return e->of = self, strcpy(e->key, key), e->value = with[1], NULL;
    }
    if (!strcmp(as(m)->name, "Invoke")) return assert(self == still_loads && !with), still_said++, NULL;
    if (!strcmp(as(m)->name, "Remove")) { struct entry *e = entry(self, game_text(with[0])); assert(e); return memset(e, 0, sizeof(*e)), NULL; }
    if (!strcmp(as(m)->name, "AddBeatmapBasicData")) return game_adds_chart(self, with[0], *(int *)with[1], with[2]), NULL;
    if (!strcmp(as(m)->cls, "BeatmapBasicData")) { assert(!*(float *)with[0] && *(void **)with[2] && !with[3] && !*(int *)with[4] && with[8] && with[9]); return NULL; }
    if (!strcmp(as(m)->cls, "TResult")) {
        struct task *t = self;
        if (no_tasks) return *thrown = self, NULL;
        t->type = t->klass;
        if (!strcmp(t->type, "Task<UserInfo>")) t->value.object = with[0];
        else memcpy(&t->value, with[0], !strcmp(t->type, "Task<LoadBeatmapLevelDataResult>") ? 16 : strcmp(t->type, "Task<AuthenticationToken>") ? 4 : sizeof(t->value.token));
    } else if (!strcmp(as(m)->name, "InitAuthenticationTokenProvider")) {
        return GAME_USER(self);
    } else if (!strcmp(as(m)->cls, "BeatmapLevel")) {
        AT(self, "BeatmapLevel", "levelID", void *) = with[2], AT(self, "BeatmapLevel", "songName", void *) = with[3], AT(self, "BeatmapLevel", "songAuthorName", void *) = with[5];
        AT(self, "BeatmapLevel", "allMappers", void *) = with[6], AT(self, "BeatmapLevel", "songDuration", float) = *(float *)with[13];
        AT(self, "BeatmapLevel", "songSubName", void *) = with[4], AT(self, "BeatmapLevel", "_beatmapKeysCache", void *) = NULL, AT(self, "BeatmapLevel", "_beatmapBasicDatas", void *) = with[16];
        assert(with[15] && with[16] && *(int *)with[14] == 1 && *(int *)with[0] == -1 && !*(bool *)with[1]);
    }
    return NULL;
}
static void *run_field(BsClass *c, const char *name) { (void)c; return (void *)(intptr_t)game_field("any", name); }
static size_t run_offset(void *f) { return (size_t)(intptr_t)f; }
static const void *run_type(void *f) { (void)f; return game_class("Dictionary"); }
static int32_t run_step(BsClass *c) { (void)c; return 24; }
static void *run_get(const char *name) {
    static const struct { const char *name; void *code; } all[] = { { "runtime_invoke", (void *)run_invoke }, { "class_get_methods", (void *)run_methods }, { "method_get_name", (void *)run_name },
        { "method_get_param_count", (void *)run_count }, { "method_get_param", (void *)run_param }, { "method_get_return_type", (void *)run_returns }, { "class_from_type", (void *)run_class },
        { "class_get_field_from_name", (void *)run_field }, { "field_get_offset", (void *)run_offset }, { "field_get_type", (void *)run_type }, { "array_element_size", (void *)run_step } };
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); i++) if (!strcmp(all[i].name, name + strlen("il2cpp_"))) return all[i].code;
    return game_runtime(name);
}
static int fields(const char *cls, const char *name) {
    static const struct { const char *cls, *name; int at; } fixed[] = { { "AuthenticationToken", "platform", 0x10 }, { "AuthenticationToken", "userId", 0x18 }, { "AuthenticationToken", "userName", 0x20 },
        { "AuthenticationToken", "sessionToken", 0x28 }, { "BeatmapKey", "beatmapCharacteristic", 0x10 }, { "BeatmapKey", "difficulty", 0x18 }, { "BeatmapKey", "levelId", 0x20 },
        { "CreateServerFormData", "maxPlayers", 0x20 }, { "GameplayServerConfiguration", "maxPlayerCount", 0x10 } };
    for (size_t i = 0; i < sizeof(fixed) / sizeof(*fixed); i++) if (!strcmp(cls, fixed[i].cls) && !strcmp(name, fixed[i].name)) return fixed[i].at;
    return game_field(cls, name);
}

// ---- The game
#define SAME(o, s) (!strcmp(game_text(o), s))
static void *user_model, *stock_task;
static void *GAME_USER(void *model) { assert(model); return ((void *(*)(void *, void *, BsMethod *))game_code("PS4PlatformUserModel", "GetUserInfo"))(user_model, NULL, ANYTHING); }
static void *stock_answer(void *self) { assert(self); return stock_task; }
static void *all_songs[5];
static void *find_level(void *model, void *id) {
    char wanted[200];
    assert(model), strcpy(wanted, game_text(id));
    for (int i = 0; i < 5; i++) if (all_songs[i] && SAME(AT(all_songs[i], "BeatmapLevel", "levelID", void *), wanted)) return all_songs[i];
    void *loaded = AT(model, "BeatmapLevelsModel", "_allLoadedBeatmapLevelsRepository", void *);
    const struct entry *e = loaded ? entry(AT(loaded, "BeatmapLevelsRepository", "_idToBeatmapLevel", void *), wanted) : NULL;
    return e ? e->value : NULL;
}
// The game's screen for multiplayer: something has to be provided before it returns.
static bool forgets;
static int provided_times;
static void provide(void *self, void *main, void *left, void *right, void *bottom, void *top) {
    assert(main && !left && !right && !bottom && !top), provided_times++;
    AT(self, "HMUI.FlowCoordinator", "_viewControllersWereProvided", bool) = true, AT(self, "HMUI.FlowCoordinator", "_providedMainViewController", void *) = main;
}
static struct task *online(void) { return ((struct task *(*)(void *, BsMethod *))game_code("PS4OnlineServicesAvailabilityModel", "GetOnlineServicesAvailabilityAsync"))(user_model, ANYTHING); }
static struct task *asked_online;
static void open_mode(void *self, bool first, bool added) {
    (void)first, assert(added);
    AT(self, "HMUI.FlowCoordinator", "_viewControllersWereProvided", bool) = false, provided_times = 0;
    if (!forgets) provide(self, AT(self, MODE, "_joiningLobbyViewController", void *), NULL, NULL, NULL, NULL);
    asked_online = online();
}
static char states[400];
static void set_state(void *self, void *name, bool on) { assert(self); snprintf(states + strlen(states), sizeof(states) - strlen(states), "%c%s ", on ? '+' : '-', game_text(name)); }
static void begin_session(void *self, int type, void *players) { assert(self && players && type == 2); strcat(states, "begin"); }
static uint8_t sent[20000];
static size_t sent_size;
static void append(void *writer, void *bytes, int from, int n) { assert(from == 0 && (uint64_t)n == BS_FIELD(uint64_t, bytes, 0x18)); memcpy(sent + sent_size, &BS_FIELD(uint8_t, bytes, 0x20), (size_t)n), sent_size += (size_t)n; AT(writer, "LiteNetLib.Utils.NetDataWriter", "_position", int) = (int)sent_size; }
static char crossed[100];
static void cross_key(void *self, void *with) { assert(with); strcpy(crossed, game_text(AT(self, KEY, "<levelID>k__BackingField", void *))); }
static void cross_1(void *self, void *level) { assert(self); strcpy(crossed, game_text(level)); }
static int crossed_status;
static void cross_2(void *self, void *level, int status) { crossed_status = status, cross_1(self, level); }
static void cross_3(void *self, void *user, void *level) { assert(user), cross_1(self, level); }
static char asked_version[40];
#define REQUEST "BGNet.Core.GameLift.GetMultiplayerInstanceRequest"
#define NUMBER(i) ((void *)(intptr_t)(i))
static void ask(void *self, void *version, int service, void *user, struct songs_asked songs, struct room_asked room, uint8_t platform, void *account, void *token, void *secret, void *code, void *times, void *ticket, void *placement, void *method) {
    assert(self && service == 1 && user == NUMBER(2) && songs.part[4] == 5 && room.part[5] == 6 && platform == 4 && account == NUMBER(7) && token == NUMBER(8) && secret == NUMBER(9) && code == NUMBER(10));
    assert(times == NUMBER(11) && ticket == NUMBER(12) && placement == NUMBER(13) && method == NUMBER(14)), strcpy(asked_version, game_text(version));
}
#define ASK(version) CALL_(void, REQUEST, ".ctor", (void *, void *, int, void *, struct songs_asked, struct room_asked, uint8_t, void *, void *, void *, void *, void *, void *, void *, void *), asked_version, game_string(version), 1, \
    NUMBER(2), (struct songs_asked){ { 1, 2, 3, 4, 5 } }, (struct room_asked){ { 1, 2, 3, 4, 5, 6 } }, 4, NUMBER(7), NUMBER(8), NUMBER(9), NUMBER(10), NUMBER(11), NUMBER(12), NUMBER(13), NUMBER(14))
static void *own_version(void) { return game_string("2.04"); }
static char content_now[400];
static void content(void *self, void *s) { assert(self), strcpy(content_now, game_text(s)); }
static bool flag_seen;
static void *session_info(void *self, void *tokens, void *user, struct songs_asked songs, struct room_asked room, void *secret, void *code, void *cancel, void *method) {
    assert(tokens == NUMBER(1) && user == NUMBER(2) && songs.part[4] == 5 && room.part[5] == 6 && secret && code && cancel == NUMBER(6) && method == NUMBER(7));
    return flag_seen = AT(AT(self, SESSIONS, "_xPlatformAuthFeatureFlag", void *), "XPlatformAuthFeatureFlag", "<UseXPlatformAuth>k__BackingField", bool), self;
}
static int found_port;
static void found(void *self, void *player, void *host, int port, void *room_id, void *secret, void *code, struct songs_asked songs, struct room_asked room, void *method) {
    assert(self && player == NUMBER(1) && host && room_id == NUMBER(3) && secret == NUMBER(4) && code == NUMBER(5) && songs.part[4] == 5 && room.part[5] == 6 && method == NUMBER(6)), found_port = port;
}
static int failures;
static void failed_1(void *self, int reason) { assert(self && reason == 3), failures++; }
static void failed_2(void *self, int reason, void *message) { assert(self && reason == 5 && message), failures++; }
static void dialog(void *self, int type, int reason) { assert(self && type == 1 && reason == 5), failures++; }
#define VERSION() game_text(CALL_(void *, "UnityEngine.Application", "get_version", (BsMethod *), ANYTHING))
#define CONTENT(s) CALL_(void, "System.Net.Http.StringContent", ".ctor", (void *, void *, void *, void *, BsMethod *), asked_online, game_string(s), NULL, NULL, NULL)
#define SESSION(provider) CALL_(void *, SESSIONS, "GetGameLiftPlayerSessionInfo", (void *, void *, void *, struct songs_asked, struct room_asked, void *, void *, void *, void *), provider, NUMBER(1), NUMBER(2), \
    (struct songs_asked){ { 1, 2, 3, 4, 5 } }, (struct room_asked){ { 1, 2, 3, 4, 5, 6 } }, game_string("secret"), game_string(""), NUMBER(6), NUMBER(7))
static int hard_calls, hard_chosen;
static void hard_part(void *self) { assert(self && !AT(self, "BeatmapDifficultyDropdown", "_beatmapDifficultyData", void *)), hard_calls++; }
static void hard_choose(void *self, int mask) { assert(self), hard_chosen = mask; }
static void quick_setup(void *self, void *given, void *settings) {
    assert(given && settings);
    GAME("BeatmapDifficultyDropdown", "SelectCellWithBeatmapDifficultyMask", (void *, int, BsMethod *), AT(self, QUICK, "_beatmapDifficultyDropdown", void *), 4, ANYTHING);
}
#define QUICK_SETUP() GAME(QUICK, "Setup", (void *, void *, void *, BsMethod *), quick, given, rpc, ANYTHING)
static bool stock_valid(void *self) { assert(self); return true; }
static int kind_now, trusted, connected_ssl, notified;
static void kind(void *self, int k) { assert(self), kind_now = k; }
static void trust(void *self) { assert(self), trusted++; }
static void notify(void *self) { assert(self), notified++; }
static void connect_now(void *self) { connected_ssl = AT(self, "IgnoranceCore.IgnoranceClient", "UseSsl", bool) + 2 * AT(self, "IgnoranceCore.IgnoranceClient", "ValidateCertificate", bool); }
static struct mask list_mask;
static bool list_tab;
static bool lists_forget;  // The game leaves out the tab all the same.
static int tabs_shown[8], tabs_count;
static void lists(void *self, struct mask m, void *pack, int category, bool hide, bool tab) {
    assert(self && !pack && category == 3 && hide), list_mask = m, list_tab = tab;
    const bool own = tab && !lists_forget;
    void *all = AT(self, LISTS, "_enabledLevelCategories", void *) = game_array(NULL, own ? 4 : 3);
    for (int i = 0; i < (own ? 4 : 3); i++) ORB_FIELD(int, all, 0x20 + 4 * i) = own ? i + 1 : i ? i + 2 : 1;
}
static void show_tabs(void *view, int category, void *all) {
    assert(view && category == 3), tabs_count = ORB_FIELD(int, all, 0x18);
    for (int i = 0; i < tabs_count; i++) tabs_shown[i] = ORB_FIELD(int, all, 0x20 + 4 * i);
}
static void *pack_of(void *model, void *id) { assert(model && !strncmp(game_text(id), LOCAL, 36)); void *p = game_new("BeatmapLevelPack"); AT(p, "BeatmapLevelPack", "packID", void *) = game_string("orbeats"); return p; }
static struct mask game_mask(void *id) { const bool own = SAME(id, "orbeats"); assert(own || SAME(id, "custom_levelpack_CustomLevels")); return own ? (struct mask){ { 0, 8, 0, 1 } } : (struct mask){ { 1, 0, 0, 0 } }; }
static void *found_objects[20];
static void *objects(void *type) {  // Those of this class in the whole game.
    void *all = game_array(type, 20);
    uint64_t n = 0;
    for (int i = 0; i < 20; i++) if (found_objects[i] && ((struct object *)found_objects[i])->klass == type) ITEM(all, n++, void *) = found_objects[i];
    return BS_FIELD(uint64_t, all, 0x18) = n, all;
}
static void media(void *self) { assert(self); }
static void info_new(void *self, int platform, void *id, void *name) { AT(self, "UserInfo", "platform", int) = platform, AT(self, "UserInfo", "platformUserId", void *) = id, AT(self, "UserInfo", "userName", void *) = name; }

#define CALL_(ret, cls, name, types, ...) ((ret (*) types)game_code(cls, name))(__VA_ARGS__)
static void write_file(const char *path, const void *data, size_t n) { const int fd = sceKernelOpen(path, 0x601, 0666); assert(fd >= 0 && write(fd, data, n) == (ssize_t)n); sceKernelClose(fd); }
static void song_file(const char *level, const char *hash, bool damaged) {
    uint8_t raw[158] = "ORBSSRC1";
    char path[160];
    memcpy(raw + 8, level, 37);
    for (int i = 0; i < 40; i++) raw[109 + i] = (uint8_t)(hash[i] >= 'A' ? hash[i] + 32 : hash[i]);
    uint64_t sum = 14695981039346656037ull;
    for (int i = 0; i < 150; i++) sum = (sum ^ raw[i]) * 1099511628211ull;
    memcpy(raw + 150, &sum, 8), raw[20] ^= damaged;
    snprintf(path, sizeof(path), ORB_HOME "/songs/%s-score-source.bin", level), write_file(path, raw, sizeof(raw));
}
static void *standard;
static void *new_level_of_game(const char *id, const char *name) {
    void *o = game_new("BeatmapLevel"), *mode = standard ? standard : game_new("BeatmapCharacteristicSO"), *keys = game_array(NULL, 9);  // One mode for all songs, as in the game.
    AT(o, "BeatmapLevel", "levelID", void *) = game_string(id), AT(o, "BeatmapLevel", "songName", void *) = game_string(name), AT(o, "BeatmapLevel", "songAuthorName", void *) = game_string("Artist");
    AT(o, "BeatmapLevel", "allMappers", void *) = game_array(NULL, 1), ITEM(AT(o, "BeatmapLevel", "allMappers", void *), 0, void *) = game_string("Mapper");
    AT(o, "BeatmapLevel", "beatsPerMinute", float) = 128, AT(o, "BeatmapLevel", "songDuration", float) = 200;
    AT(mode, "BeatmapCharacteristicSO", "_serializedName", void *) = game_string("Standard"), standard = mode;
    BS_FIELD(uint64_t, keys, 0x18) = 2;
    for (int i = 0; i < 2; i++) ITEM(keys, 3 * i, void *) = mode, BS_FIELD(int, keys, 0x20 + 24 * i + 8) = 3 + i;
    AT(AT(o, "BeatmapLevel", "_beatmapBasicDatas", void *) = game_new("Dictionary"), "charts", "keys", void *) = keys;
    return AT(o, "BeatmapLevel", "_beatmapKeysCache", void *) = keys, o;
}
static void game_adds_chart(void *level, void *mode, int difficulty, void *data) {
    assert(data && mode && !AT(level, "BeatmapLevel", "allLighters", void *));
    void *all = AT(level, "BeatmapLevel", "_beatmapBasicDatas", void *), *keys = AT(all, "charts", "keys", void *), *more = game_array(NULL, 30);
    const uint64_t n = keys ? BS_FIELD(uint64_t, keys, 0x18) : 0;
    if (n) memcpy(&ITEM(more, 0, char), &ITEM(keys, 0, char), 24 * n);
    BS_FIELD(uint64_t, more, 0x18) = n + 1, ITEM(more, 3 * n, void *) = mode;
    for (uint64_t i = 0; i < n; i++) assert(ITEM(keys, 3 * i, void *) != mode || BS_FIELD(int, keys, 0x20 + 24 * i + 8) != difficulty);  // The game's list throws when a chart is there already.
    BS_FIELD(int, more, 0x20 + 24 * n + 8) = difficulty;
    AT(all, "charts", "keys", void *) = more;  // The game makes the list of charts when it is asked for it.
}
static void *count_charts(void *level) {
    if (!AT(level, "BeatmapLevel", "_beatmapKeysCache", void *)) AT(level, "BeatmapLevel", "_beatmapKeysCache", void *) = AT(AT(level, "BeatmapLevel", "_beatmapBasicDatas", void *), "charts", "keys", void *);
    return NULL;
}
static void *new_key(const char *level, int difficulty) {
    void *k = game_new(KEY);
    AT(k, KEY, "<levelID>k__BackingField", void *) = game_string(level), AT(k, KEY, "<beatmapCharacteristicSerializedName>k__BackingField", void *) = game_string("Standard");
    return AT(k, KEY, "<difficulty>k__BackingField", int) = difficulty, k;
}

// ---- The server's side
static const uint8_t *s_at, *s_end;
static uint32_t s_int(void) { uint32_t v; assert(s_end - s_at >= 4); return memcpy(&v, s_at, 4), s_at += 4, v; }
static int s_byte(void) { assert(s_at < s_end); return *s_at++; }
static const char *s_text(void) { static char out[8][400]; static int n; const uint32_t size = s_int(); assert(size < 400 && size <= (size_t)(s_end - s_at)); n = (n + 1) % 8; memcpy(out[n], s_at, size), out[n][size] = 0, s_at += size; return out[n]; }
static float s_float(void) { const uint32_t v = s_int(); float f; return memcpy(&f, &v, 4), f; }
static int s_songs, s_players;
static char s_needs[200];
static void serve(void) {  // Everything in `sent`.
    s_at = sent, s_songs = s_players = 0, s_needs[0] = 0;
    const uint8_t *const end = s_end = sent + sent_size;
    if (!sent_size) return;
    assert(s_byte() == 0 && s_byte() == 127 && s_byte() == 0);
    while (s_at < end) {
        uint32_t size = 0;
        for (int shift = 0;; shift += 7) { const int b = s_byte(); size |= (uint32_t)(b & 127) << shift; if (b < 128) break; }
        assert(size && size <= (size_t)(end - s_at)), s_end = s_at + size;
        assert(s_byte() == 7 && s_byte() == 100);
        const char *message = s_text();
        if (!strcmp(message, "MpPlayerData")) { s_players++, assert(!*s_text() && s_int() == 4 && !strcmp(s_text(), "1.40.8")); }
        else {
            assert(!strcmp(message, "MpBeatmapPacket")), s_songs++;
            assert(!strcmp(s_text(), HASH_A) && !strcmp(s_text(), "Song") && !*s_text() && !strcmp(s_text(), "Artist") && !strcmp(s_text(), "Mapper"));
            assert(s_float() == 128 && s_float() == 200 && !strcmp(s_text(), "Standard") && s_int() == 4);
            for (int n = s_byte(); n--;) { sprintf(s_needs + strlen(s_needs), "%d:", s_byte()); for (int k = s_byte(); k--;) sprintf(s_needs + strlen(s_needs), "%s,", s_text()); }
            for (int n = s_byte(); n--;) { assert(!strcmp(s_text(), "Lights")), assert(!strcmp(s_text(), "Somebody") && !*s_text()); }
            assert(s_byte() == 0);
        }
        assert(s_at == s_end), s_end = end;
    }
}
static size_t message(uint8_t *to, const struct picked *p) {
    uint8_t room[PART];
    struct out part = { room, 0, sizeof(room), false }, all = { to, 0, 6000, false };
    put(&all, "\5\0\0", 3);
    const uint8_t other[] = { 3, 7, 0, 9 };  // A part of the game itself.
    put(&all, other, sizeof(other)), write_picked(&part, p), add_part(&all, &part), put(&all, other, sizeof(other));
    return all.n;
}
static void receive(void *players, const uint8_t *data, size_t n) {
    void *reader = game_new("reader"), *bytes = game_array(NULL, n);
    memcpy(&BS_FIELD(uint8_t, bytes, 0x20), data, n);
    AT(reader, "LiteNetLib.Utils.NetDataReader", "_data", void *) = bytes, AT(reader, "LiteNetLib.Utils.NetDataReader", "_dataSize", int) = (int)n;
    GAME("ConnectedPlayerManager", "HandleNetworkReceive", (void *, void *, void *, int, BsMethod *), players, players, reader, 0, NULL);
}

#define PLAY_PARTS 1
#include "beat-together-play.h"
#undef PLAY_PARTS

int main(void) {
    static struct orb_api api;
    assert(mkdtemp(disk));
    api = game_api, api.runtime = run_get, api.field = fields, orb = &api, module_symbol = maps_symbol;
    sceKernelMkdir("/data", 0777), sceKernelMkdir("/data/orbeats", 0777), sceKernelMkdir(ORB_HOME "/songs", 0777), sceKernelMkdir(ORB_HOME "/songs/" LOCAL "-media", 0777), sceKernelMkdir(ORB_HOME "/songs/" HARD "-media", 0777);
    song_file(LOCAL, HASH_A, false), song_file(HARD, HASH_B, false), song_file("bsd_additive_0123456789abcdef0123456b", HASH_C, true);
#define INFO(needs) "{\"songcore\":{\"characteristics\":{\"Standard\":{\"difficulties\":{\"ExpertPlus\":{" needs "}}}},\"contributors\":[{\"name\":\"Somebody\",\"role\":\"Lights\"}]}}"
    write_file(ORB_HOME "/songs/" LOCAL "-media/map-info.json", INFO("\"requirements\":[\"Chroma\"]"), strlen(INFO("\"requirements\":[\"Chroma\"]")));
    write_file(ORB_HOME "/songs/" HARD "-media/map-info.json", INFO("\"requirements\":[\"Noodle Extensions\"]"), strlen(INFO("\"requirements\":[\"Noodle Extensions\"]")));
    all_songs[0] = new_level_of_game(LOCAL, "Song"), all_songs[1] = new_level_of_game(HARD, "Hard"), all_songs[2] = new_level_of_game("BeatSaber", "Beat Saber");

    DEF("PS4PlatformUserModel", "GetUserInfo", 1, stock_answer), DEF("PlatformAuthenticationTokenProvider", "GetAuthenticationToken", 0, stock_answer), DEF("PS4PSPlusHelper", "GetPremiumStatusAsync", 1, stock_answer);
    DEF("PS4OnlineServicesAvailabilityModel", "GetOnlineServicesAvailabilityAsync", 0, stock_answer), DEF(MODE, "DidActivate", 3, open_mode), DEF("HMUI.FlowCoordinator", "ProvideInitialViewControllers", 5, provide), DEF("NetworkPlayerEntitlementChecker", "GetEntitlementStatus", 1, stock_answer), DEF("BeatmapLevelsModel", "GetBeatmapLevel", 1, find_level);
    DEF("MultiplayerSessionManager", "SetLocalPlayerState", 2, set_state), DEF("MultiplayerSessionManager", "StartSession", 2, begin_session), DEF("LiteNetLib.Utils.NetDataWriter", "Put", 3, append);
    DEF(KEY, "LiteNetLib.Utils.INetSerializable.Serialize", 1, cross_key), DEF("MenuRpcManager", "InvokeGetIsEntitledToLevel", 2, cross_3), DEF("MenuRpcManager", "InvokeSetIsEntitledToLevel", 3, cross_3);
    DEF("MenuRpcManager", "SetIsEntitledToLevel", 2, cross_2), DEF("MenuRpcManager", "LevelLoadError", 1, cross_1), DEF("MenuRpcManager", "LevelLoadSuccess", 1, cross_1);
    DEF(REQUEST, ".ctor", 13, ask), DEF("MultiplayerStatusModel", "IsAvailabilityTaskValid", 0, stock_valid), DEF("QuickPlaySetupModel", "IsQuickPlaySetupTaskValid", 0, stock_valid);
    DEF("UnifiedNetworkPlayerModel", "SetActiveNetworkPlayerModelType", 1, kind), DEF("ClientCertificateValidator", "ValidateCertificateChainInternal", 3, trust), DEF("MultiplayerPsPlusFeatureNotifier", "OnEnable", 0, notify);
    DEF("IgnoranceCore.IgnoranceClient", "Start", 0, connect_now), DEF(LISTS, "Setup", 5, lists), DEF("SelectLevelCategoryViewController", "Setup", 2, show_tabs), DEF("BeatmapLevelsModel", "GetLevelPackForLevelId", 1, pack_of), DEF("SongPackMask", "op_Implicit", 1, game_mask);
    DEF("UnityEngine.Resources", "FindObjectsOfTypeAll", 1, objects), DEF("StaticPreviewMediaData", ".ctor", 2, media), DEF("UserInfo", ".ctor", 3, info_new);
    DEF("UnityEngine.Application", "get_version", 0, own_version), DEF("System.Net.Http.StringContent", ".ctor", 3, content), DEF(SESSIONS, "GetGameLiftPlayerSessionInfo", 7, session_info);
    DEF("GameLiftConnectionManager", "HandleConnectToServerSuccess", 8, found), DEF("ConnectionFailedException", ".ctor", 1, failed_1), DEF("ConnectionFailedException", ".ctor", 2, failed_2), DEF(MODE, "PresentConnectionErrorDialog", 2, dialog);
    DEF("BeatmapDifficultyDropdown", "Start", 0, hard_part), DEF("BeatmapDifficultyDropdown", "OnDestroy", 0, hard_part), DEF("BeatmapDifficultyDropdown", "SelectCellWithBeatmapDifficultyMask", 1, hard_choose), DEF(QUICK, "Setup", 2, quick_setup);
    play_methods();
    assert(start());

    void *mode = game_new(MODE), *status = game_new("MultiplayerStatusModel"), *config = game_new("NetworkConfigSO"), *unified = game_new("unified"), *lift = game_new("lift"), *model = game_new("BeatmapLevelsModel");
    void *session = game_new("session"), *players = game_new("players"), *writer = game_new("writer"), *rpc = game_new("rpc"), *client = game_new("client"), *checker = game_new("checker"), *list = game_new("list");
    void *repository = AT(model, "BeatmapLevelsModel", "_allLoadedBeatmapLevelsRepository", void *) = game_new("repository"), *by_id = AT(repository, "BeatmapLevelsRepository", "_idToBeatmapLevel", void *) = game_new("songs");
    AT(model, "BeatmapLevelsModel", "_allExistingBeatmapLevelsRepository", void *) = repository, found_objects[0] = game_new("NetworkPlayerEntitlementChecker"), AT(found_objects[0], "NetworkPlayerEntitlementChecker", "_beatmapLevelsModel", void *) = model;
    user_model = game_new("user"), stock_task = game_new("stock"), g_asked_user = NULL;
    AT(mode, MODE, "_multiplayerStatusModel", void *) = status, AT(status, "MultiplayerStatusModel", "_networkConfig", void *) = config, AT(mode, MODE, "_unifiedNetworkPlayerModel", void *) = unified;
    AT(unified, "UnifiedNetworkPlayerModel", "_gameLiftNetworkPlayerModel", void *) = lift, AT(players, "ConnectedPlayerManager", "_reliableDataWriter", void *) = writer;
    AT(config, "NetworkConfigSO", "_graphUrl", void *) = game_string("https://stock"), AT(config, "NetworkConfigSO", "_multiplayerStatusUrl", void *) = game_string("https://status"), AT(config, "NetworkConfigSO", "_quickPlaySetupUrl", void *) = game_string("https://quick");
    AT(config, "NetworkConfigSO", "_maxPartySize", int) = 5, AT(checker, "NetworkPlayerEntitlementChecker", "_beatmapLevelsModel", void *) = AT(list, LISTS, "_beatmapLevelsModel", void *) = model;
#define PROVIDER ORB_FIELD(void *, lift, game_field("any", "_authenticationTokenProviderTask"))
#define OPEN() GAME(MODE, "DidActivate", (void *, bool, bool, bool, BsMethod *), mode, true, true, false, NULL)
#define LEAVE(removed) GAME(MODE, "DidDeactivate", (void *, bool, bool, BsMethod *), mode, removed, false, NULL)
#define TASK(cls, name, argc) ((struct task *)CALL_(void *, cls, name, (void *, void *, BsMethod *), user_model, NULL, ANYTHING))
#define PLUS() TASK("PS4PSPlusHelper", "GetPremiumStatusAsync", 1)
#define URL(name) game_text(AT(config, "NetworkConfigSO", name, void *))
#define STATUS_OF(id) CALL_(struct task *, "NetworkPlayerEntitlementChecker", "GetEntitlementStatus", (void *, void *, BsMethod *), checker, game_string(id), ANYTHING)
#define VALID(cls, name) CALL_(bool, cls, name, (void *, BsMethod *), status, NULL)
#define LEVEL(id) CALL_(void *, "BeatmapLevelsModel", "GetBeatmapLevel", (void *, void *, BsMethod *), model, game_string(id), NULL)

    AT(mode, MODE, "_joiningLobbyViewController", void *) = game_new("joining");

    // Without another server the game is left alone.
    where.now = STOCK, forgets = true, OPEN(), assert(!provided_times && (void *)asked_online == stock_task), forgets = false, LEAVE(true);
    where.now = STOCK, OPEN();
    assert(!strcmp(URL("_graphUrl"), "https://stock") && !PROVIDER && (void *)PLUS() == stock_task && (void *)TASK("PS4PlatformUserModel", "GetUserInfo", 1) == stock_task);
    ASK("2.04"), assert(!strcmp(asked_version, "2.04"));
    void *quick = game_new("quick"), *given = game_new("given"), *hard = AT(quick, QUICK, "_beatmapDifficultyDropdown", void *) = game_new("hard"), *packs = AT(quick, QUICK, "_songPacksDropdown", void *) = game_new("packs");
#define EACH(name, type) AT(hard, "BeatmapDifficultyDropdown", name, type)
#define PACKS(name, type) AT(packs, "QuickPlaySongPacksDropdown", name, type)
    EACH("_beatmapDifficultyData", void *) = quick, PACKS("_initialized", bool) = true;
    QUICK_SETUP(), assert(!EACH("<includeAllDifficulties>k__BackingField", bool) && hard_chosen == 4 && !hard_calls && PACKS("_initialized", bool));
#define QUESTION(version) "{\"version\":\"" version "\",\"service_environment\":1,\"user_id\":\"ab\"}"
    void *provider = game_new("provider"), *flag = AT(provider, SESSIONS, "_xPlatformAuthFeatureFlag", void *) = game_new("flag");
    AT(flag, "XPlatformAuthFeatureFlag", "<UseXPlatformAuth>k__BackingField", bool) = true;
    assert(!strcmp(VERSION(), "2.04") && SESSION(provider) == provider && flag_seen), CONTENT(QUESTION("2.04")), assert(!strcmp(content_now, QUESTION("2.04")));
    GAME("ClientCertificateValidator", "ValidateCertificateChainInternal", (void *, void *, void *, void *, BsMethod *), mode, NULL, NULL, NULL, NULL), assert(trusted == 1);
    GAME(LISTS, "Setup", (void *, struct mask, void *, int, bool, bool, BsMethod *), list, (struct mask){ { 1, 0, 0, 0 } }, NULL, 3, true, false, NULL), assert(list_mask.part[0] == 1 && !list_mask.part[1] && !list_tab);
    assert(LEVEL(CUSTOM HASH_C) == NULL && (void *)STATUS_OF(LOCAL) == stock_task && g_songs < 0);
    LEAVE(true);
#define LIST(tab) GAME(LISTS, "Setup", (void *, struct mask, void *, int, bool, bool, BsMethod *), list, (struct mask){ { 1, 0, 0, 0 } }, NULL, 3, true, tab, NULL)

    // Another server: its addresses, a player without PSN, and new answers instead of the old ones.
    AT(user_model, "PS4PlatformUserModel", "_ps4PlatformManager", void *) = game_new("manager"), AT(AT(user_model, "PS4PlatformUserModel", "_ps4PlatformManager", void *), "PS4PlatformManager", "_userName", void *) = game_string("Kai");
    where.now = BEAT_TOGETHER, assert((void *)TASK("PS4PlatformUserModel", "GetUserInfo", 1) == stock_task), OPEN();
    assert(!strcmp(URL("_graphUrl"), "http://master.beattogether.systems:8989")), assert(!strcmp(URL("_multiplayerStatusUrl"), "http://master.beattogether.systems/status")), assert(!strcmp(URL("_quickPlaySetupUrl"), "http://master.beattogether.systems/status/mp_override.json"));
    assert(AT(config, "NetworkConfigSO", "_maxPartySize", int) == 20 && AT(config, "NetworkConfigSO", "_forceGameLift", bool));
    assert(!VALID("MultiplayerStatusModel", "IsAvailabilityTaskValid") && VALID("MultiplayerStatusModel", "IsAvailabilityTaskValid") && !VALID("QuickPlaySetupModel", "IsQuickPlaySetupTaskValid") && !VALID("QuickPlaySetupModel", "IsQuickPlaySetupTaskValid"));
    struct task *who = PROVIDER;
    assert(who && !strcmp(who->type, "Task<UserInfo>") && AT(who->value.object, "UserInfo", "platform", int) == 3 && SAME(AT(who->value.object, "UserInfo", "userName", void *), "Kai"));
    char number[40];
    strcpy(number, game_text(AT(who->value.object, "UserInfo", "platformUserId", void *))), assert(strlen(number) == 32 && !strcmp(game_option[0], "beat-together-id") && !strcmp(game_option[1], number));
    called.now = 1, who = TASK("PS4PlatformUserModel", "GetUserInfo", 1);
    assert(SAME(AT(who->value.object, "UserInfo", "platformUserId", void *), number)), assert(!strncmp(game_text(AT(who->value.object, "UserInfo", "userName", void *)), "Player ", 7));
    AT(user_model, "PlatformAuthenticationTokenProvider", "_userId", void *) = game_string(number);
    who = CALL_(struct task *, "PlatformAuthenticationTokenProvider", "GetAuthenticationToken", (void *, BsMethod *), user_model, ANYTHING);
    assert(!strcmp(who->type, "Task<AuthenticationToken>") && who->value.token.platform == 4 && SAME(who->value.token.user, number) && *game_text(who->value.token.token));
    assert(!strcmp(PLUS()->type, "Task<GetPremiumStatusResult>") && !PLUS()->value.status && !strcmp(asked_online->type, "Task<OnlineServicesAvailability>") && !asked_online->value.status && provided_times == 1);
    no_tasks = true, assert((void *)PLUS() == stock_task && (void *)online() == stock_task), no_tasks = false;
    forgets = true, OPEN(), assert(provided_times == 1 && AT(mode, "HMUI.FlowCoordinator", "_providedMainViewController", void *) == AT(mode, MODE, "_joiningLobbyViewController", void *)), forgets = false;
    ASK("1.40.7_1"), assert(!strcmp(asked_version, "1.40.8"));  // The matchmaker would take it, but not the room.
    ASK("2.04"), assert(!strcmp(asked_version, "1.40.8"));
    // Quick Play: every difficulty at once, and the packs of the server. The lists are made again only when the server is another one.
    AT(given, "QuickPlaySetupData", "quickPlayAvailablePacksOverride", void *) = client;
    QUICK_SETUP(), assert(EACH("<includeAllDifficulties>k__BackingField", bool) && hard_chosen == 31 && hard_calls == 2 && !PACKS("_initialized", bool) && PACKS("_quickPlaySongPacksOverride", void *) == client);
    PACKS("_initialized", bool) = true, EACH("_beatmapDifficultyData", void *) = quick, QUICK_SETUP(), assert(hard_calls == 2 && PACKS("_initialized", bool));
    // The game may ask without the constructor. Then the version has to be right in what it reads and in what it sends.
    assert(!strcmp(VERSION(), "1.40.8") && SESSION(provider) == provider && !flag_seen);
    CONTENT(QUESTION("2.04")), assert(!strcmp(content_now, QUESTION("1.40.8")) && !strstr(game_log, "songs: ")), CONTENT(QUESTION("1.40.8")), assert(!strcmp(content_now, QUESTION("1.40.8")));
#define CHOICE "\"beatmap_level_selection_mask\":{\"difficulties\":31,\"song_packs\":\"/8\"},\"gameplay_server_configuration\":{\"invite_policy\":1},\"user_id\":\"secret-id\"}"
    CONTENT("{\"version\":\"1.40.100_6626\",\"service_environment\":1," CHOICE), assert(!strcmp(content_now, "{\"version\":\"1.40.8\",\"service_environment\":1," CHOICE));
    assert(strstr(game_log, "\"song_packs\":\"/8\"") && strstr(game_log, "\"invite_policy\":1") && strstr(game_log, "as 1.40.100_6626") && !strstr(game_log, "secret-id"));  // No player in the log.
    CONTENT("{\"version\":\"2.04\"}"), assert(!strcmp(content_now, "{\"version\":\"2.04\"}")), CONTENT("{\"service_environment\":1,\"version\":\"2"), assert(!strcmp(content_now, "{\"service_environment\":1,\"version\":\"2"));
    CALL_(void, "GameLiftConnectionManager", "HandleConnectToServerSuccess", (void *, void *, void *, int, void *, void *, void *, struct songs_asked, struct room_asked, void *), mode, NUMBER(1), game_string("127.0.0.1"), 30001, NUMBER(3), NUMBER(4),
          NUMBER(5), (struct songs_asked){ { 1, 2, 3, 4, 5 } }, (struct room_asked){ { 1, 2, 3, 4, 5, 6 } }, NUMBER(6)), assert(found_port == 30001 && strstr(game_log, "127.0.0.1:30001"));
    failures = 0, hk_failed_1(mode, 3, NULL), hk_failed_2(mode, 5, game_string("why"), NULL), GAME(MODE, "PresentConnectionErrorDialog", (void *, int, int, BsMethod *), mode, 1, 5, NULL), assert(failures == 3 && strstr(game_log, "reason 5: why"));
    GAME("UnifiedNetworkPlayerModel", "SetActiveNetworkPlayerModelType", (void *, int, BsMethod *), unified, 1, NULL), assert(kind_now == 0);
    GAME("ClientCertificateValidator", "ValidateCertificateChainInternal", (void *, void *, void *, void *, BsMethod *), mode, NULL, NULL, NULL, NULL), assert(trusted == 1);
    AT(client, "IgnoranceCore.IgnoranceClient", "UseSsl", bool) = AT(client, "IgnoranceCore.IgnoranceClient", "ValidateCertificate", bool) = true;
    GAME("IgnoranceCore.IgnoranceClient", "Start", (void *, BsMethod *), client, NULL), assert(!connected_ssl);
    GAME("MultiplayerPsPlusFeatureNotifier", "OnEnable", (void *, BsMethod *), mode, NULL), assert(!notified);
    LIST(false), assert(list_mask.part[0] == 1 && list_mask.part[1] == 8 && list_mask.part[3] == 1 && list_tab);
    GAME(LISTS, "Setup", (void *, struct mask, void *, int, bool, bool, BsMethod *), list, (struct mask){ { 2, 0, 0, 0 } }, NULL, 3, true, false, NULL);
    assert(list_mask.part[0] == 2 && !list_mask.part[1] && !list_tab);  // A room for the game's own songs.
    LEAVE(true), LIST(false), assert(list_mask.part[1] == 0 && !list_tab), OPEN(), LIST(false), assert(list_mask.part[1] == 8 && !list_tab);  // The tab only where it is outside of multiplayer, too.
    LEAVE(true), LIST(true), OPEN(), LIST(false), assert(list_tab && !tabs_count);
    AT(list, LISTS, "_selectLevelCategoryViewController", void *) = game_new("tabs"), lists_forget = true, LIST(false);
    assert(tabs_count == 4 && tabs_shown[0] == 1 && tabs_shown[1] == 2 && tabs_shown[2] == 3 && tabs_shown[3] == 4 && has_own_tab(AT(list, LISTS, "_enabledLevelCategories", void *)));
    tabs_count = 0, GAME(LISTS, "Setup", (void *, struct mask, void *, int, bool, bool, BsMethod *), list, (struct mask){ { 2, 0, 0, 0 } }, NULL, 3, true, false, NULL), assert(!tabs_count);  // A room for the game's own songs stays one.
    lists_forget = false;
    assert(g_songs == 2);  // Not the damaged one.

    // IDs: here, on the way, and back. The game's own ones stay.
    void *key = new_key(LOCAL, 4);
#define CROSS(expected, ...) (GAME(__VA_ARGS__), assert(!strcmp(crossed, expected)))
    CROSS(CUSTOM HASH_A, KEY, "LiteNetLib.Utils.INetSerializable.Serialize", (void *, void *, BsMethod *), key, writer, NULL), assert(SAME(AT(key, KEY, "<levelID>k__BackingField", void *), LOCAL));
    void *other = new_key("custom_level_0123456789abcdef0123456789abcdef01234567", 4), *stock = new_key("BeatSaber", 1);
    GAME(KEY, "LiteNetLib.Utils.INetSerializable.Deserialize", (void *, void *, BsMethod *), other, writer, NULL), assert(SAME(AT(other, KEY, "<levelID>k__BackingField", void *), LOCAL));
    CROSS("BeatSaber", KEY, "LiteNetLib.Utils.INetSerializable.Serialize", (void *, void *, BsMethod *), stock, writer, NULL);
    CROSS(LOCAL, "MenuRpcManager", "InvokeGetIsEntitledToLevel", (void *, void *, void *, BsMethod *), rpc, rpc, game_string(CUSTOM HASH_A), NULL);
    CROSS(CUSTOM HASH_C, "MenuRpcManager", "InvokeGetIsEntitledToLevel", (void *, void *, void *, BsMethod *), rpc, rpc, game_string(CUSTOM HASH_C), NULL);
    CROSS(CUSTOM HASH_A, "MenuRpcManager", "SetIsEntitledToLevel", (void *, void *, int, BsMethod *), rpc, game_string(LOCAL), 3, NULL);
    CROSS(CUSTOM HASH_B, "MenuRpcManager", "LevelLoadSuccess", (void *, void *, BsMethod *), rpc, game_string(HARD), NULL);
    // Songs that are here, that need a map mod, that are not here, and the game's own.
    assert(STATUS_OF(LOCAL)->value.status == 3 && STATUS_OF(HARD)->value.status == 3 && STATUS_OF(CUSTOM HASH_C)->value.status == 1 && (void *)STATUS_OF("BeatSaber") == stock_task);  // One difficulty of the second can be played.

    // A room: state, who I am, my song, and again for everyone who comes later.
    GAME("MultiplayerSessionManager", "StartSession", (void *, int, void *, BsMethod *), session, 2, players, NULL);
    assert(!strcmp(states, "-finished_level -was_active_at_level_start -is_active +modded begin"));
#define FLUSH() (sent_size = 0, AT(writer, "LiteNetLib.Utils.NetDataWriter", "_position", int) = 0, GAME("ConnectedPlayerManager", "FlushReliableQueue", (void *, BsMethod *), players, NULL), serve())
    FLUSH(), assert(!sent_size);
    LEVEL(LOCAL), GAME("MenuRpcManager", "RecommendBeatmap", (void *, void *, BsMethod *), rpc, key, NULL), FLUSH(), assert(s_songs == 1 && !s_players && !strcmp(s_needs, "3:4:Chroma,"));
    FLUSH(), assert(!sent_size);
    GAME("MultiplayerSessionManager", "HandlePlayerConnected", (void *, void *, BsMethod *), session, session, NULL), FLUSH(), assert(s_songs == 1 && s_players == 1);
    // Behind parts that the game has written itself.
    GAME("MultiplayerSessionManager", "HandlePlayerConnected", (void *, void *, BsMethod *), session, session, NULL);
    memcpy(sent, "\0\177\0", 3), sent_size = 3, AT(writer, "LiteNetLib.Utils.NetDataWriter", "_position", int) = 3, GAME("ConnectedPlayerManager", "FlushReliableQueue", (void *, BsMethod *), players, NULL), serve(), assert(s_songs == 1 && s_players == 1);
    GAME("MenuRpcManager", "ClearRecommendedBeatmap", (void *, BsMethod *), rpc, NULL), GAME("MultiplayerSessionManager", "HandlePlayerConnected", (void *, void *, BsMethod *), session, session, NULL), FLUSH(), assert(!s_songs && s_players == 1);
    GAME("MenuRpcManager", "RecommendBeatmap", (void *, void *, BsMethod *), rpc, stock, NULL), FLUSH(), assert(!sent_size);

    // What the others pick: known by name when it is not here.
    static uint8_t packet[7000], broken[7000];
    static struct picked p = { .name = "Far <b>Song\xC3\xA9\xFF", .artist = "They", .mapper = "Them", .mode = "Standard", .bpm = 90, .duration = 61, .difficulty = 2 };
    strcpy(p.hash, HASH_C);
    void *before = LEVEL(CUSTOM HASH_B "x");  // Nobody has said anything about this one.
    assert(before && !strcmp(game_text(AT(before, "BeatmapLevel", "songName", void *)), "Custom song FEDCBA98"));
    size_t n = message(packet, &p);
    receive(players, packet, n);
    void *shown = LEVEL(CUSTOM HASH_C);
    assert(shown && shown == LEVEL(CUSTOM HASH_C) && SAME(AT(shown, "BeatmapLevel", "levelID", void *), CUSTOM HASH_C) && SAME(ITEM(AT(shown, "BeatmapLevel", "allMappers", void *), 0, void *), "Them"));
    assert(AT(shown, "BeatmapLevel", "songDuration", float) == 61 && !strncmp(game_text(AT(shown, "BeatmapLevel", "songName", void *)), "Far bSong", 9));
    assert(LEVEL("NoSuchLevel") == NULL && LEVEL(LOCAL) == all_songs[0]);
    uint8_t asks[] = "\0\0\0\x15\7\144\17\0\0\0GetMpPlayerData";
    receive(players, asks, sizeof(asks) - 1), FLUSH(), assert(s_players == 1 && !s_songs);
    asks[2] = ENCRYPTED, receive(players, asks, sizeof(asks) - 1), FLUSH(), assert(!sent_size), asks[2] = 0;
    receive(session, asks, sizeof(asks) - 1), FLUSH(), assert(!sent_size);  // Another connection.
    // Damaged packets of any kind.
    for (unsigned seed = 1; seed < 40000; seed++) {
        srand(seed), p.name[0] = (char)rand();
        const size_t size = seed % 3 ? n : (size_t)rand() % n;
        memcpy(broken, packet, n);
        for (int i = rand() % 9; i--;) broken[(size_t)rand() % n] = (uint8_t)rand();
        uint8_t *exact = malloc(size + 1);
        memcpy(exact, broken, size), g_inside = false, each_message(exact, size, heard), g_inside = true, free(exact);
    }
    g_send.n = 0;

#include "beat-together-play.h"

    // Songs switched off: nothing of them goes out.
    custom.now = 0;
    CROSS(LOCAL, KEY, "LiteNetLib.Utils.INetSerializable.Serialize", (void *, void *, BsMethod *), key, writer, NULL), assert(STATUS_OF(LOCAL)->value.status == 1 && LEVEL(CUSTOM HASH_C));  // There is still something to show.
    GAME("MenuRpcManager", "RecommendBeatmap", (void *, void *, BsMethod *), rpc, key, NULL), FLUSH(), assert(!sent_size), custom.now = 1;

    // To a song and back, then out; and the player's own server.
    LEAVE(false), assert(g_inside), LEAVE(true), assert(!g_inside && (void *)PLUS() == stock_task && (void *)online() == stock_task && (void *)TASK("PS4PlatformUserModel", "GetUserInfo", 1) == stock_task);
    where.now = OWN_SERVER, OPEN(), assert(!strcmp(URL("_graphUrl"), "https://stock") && !strcmp(URL("_quickPlaySetupUrl"), "https://quick") && AT(config, "NetworkConfigSO", "_maxPartySize", int) == 5 && PROVIDER == stock_task);
#define OWN "{\"ApiUrl\":\"https://example.org:8989\",\"StatusUri\":\"https://example.org/status\",\"MaxPartySize\":300,\"DisableSsl\":false}"
    write_file(ORB_HOME "/beat-together.json", OWN, strlen(OWN)), LEAVE(true), OPEN();
    assert(!strcmp(URL("_graphUrl"), "https://example.org:8989") && AT(config, "NetworkConfigSO", "_maxPartySize", int) == 20 && !VALID("MultiplayerStatusModel", "IsAvailabilityTaskValid"));
    GAME("IgnoranceCore.IgnoranceClient", "Start", (void *, BsMethod *), client, NULL), assert(connected_ssl == 1);
    static const char *const wrong[] = { "", "{", "{\"ApiUrl\":\"ftp://x\",\"StatusUri\":\"http://xyz\"}", "{\"ApiUrl\":\"http://a b\",\"StatusUri\":\"http://xyz\"}", "[1]" };
    for (int i = 0; i < 5; i++) { write_file(ORB_HOME "/beat-together.json", wrong[i], strlen(wrong[i])), LEAVE(true), OPEN(); assert(!strcmp(URL("_graphUrl"), "https://stock")); }
    AT(given, "QuickPlaySetupData", "quickPlayAvailablePacksOverride", void *) = NULL;
    QUICK_SETUP(), assert(!EACH("<includeAllDifficulties>k__BackingField", bool) && hard_chosen == 4 && hard_calls == 4 && !PACKS("_quickPlaySongPacksOverride", void *));  // The game's own server again.
    puts("rooms, names, song IDs, messages, damaged packets, starts without the song and large rooms: all good");
}
