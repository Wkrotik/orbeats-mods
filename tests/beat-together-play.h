// The second half of beat-together.c: what happens to a song in a room. Included twice: the game's side, and the scenarios.
#ifdef PLAY_PARTS
static char local_state[200];
static bool i_have(void *self, void *name) { assert(self && SAME(name, WANTS)); return strstr(local_state, WANTS) != NULL; }
#define STATES(p) AT(p, PLAYER, "_userName", void *)
static bool player_has(void *player, void *name) { char all[200]; strcpy(all, game_text(STATES(player))); return strstr(all, game_text(name)) != NULL; }
static void *new_player(const char *id, const char *state) {
    void *p = game_new(PLAYER);
    return AT(p, PLAYER, "_userId", void *) = game_string(id), STATES(p) = game_string(state), AT(p, PLAYER, "_isMe", bool) = !strcmp(id, "me"), p;
}
static void *list_of(void *items, int n) { void *l = game_new("List`1"); BS_FIELD(void *, l, 0x10) = items, BS_FIELD(int, l, 0x18) = n; return l; }

static int ticks;
static void *real_notes;
static void stock_tick(void *self) {
    ticks++;
    int *step = &AT(self, LOADER, "_loaderState", int);
    struct task *task = AT(self, LOADER, "_getBeatmapLevelResultTask", void *);
    if (*step == 1) *step = 2, AT(self, LOADER, "_beatmapLevelData", void *) = task && task->type && !strcmp(task->type, "Task<LoadBeatmapLevelDataResult>") ? (assert(task->value.loaded.error && !task->value.loaded.notes), NULL) : real_notes;
}
// Song Downloader, with one map at a time.
#include "live.h"
static struct orb_map map_now;
static char map_asked[41];
static int maps_wanted;
static bool maps_work, maps_full;
static bool maps_ready(void) { return maps_work; }
static bool maps_want(const char *hash) {
    assert(maps_work && strlen(hash) == 40), maps_wanted++;
    if (maps_full) return false;
    if (strcmp(map_asked, hash) || (map_now.step == ORB_MAP_FAILED && map_now.again)) strcpy(map_asked, hash), memset(&map_now, 0, sizeof(map_now)), map_now.step = ORB_MAP_WAITING;
    return map_now.step != ORB_MAP_FAILED;
}
static bool maps_map(const char *hash, struct orb_map *out) { return map_asked[0] && !strcmp(hash, map_asked) ? *out = map_now, true : false; }
static const struct orb_maps maps_fake = { ORB_MAPS_MARK, maps_ready, maps_want, maps_map };
static void *maps_symbol(int module, const char *name) { return module == 5 && !strcmp(name, ORB_MAPS_SYMBOL) ? (void *)&maps_fake : live_symbol(module, name); }
static void *loads(void *self, void *setup) { assert(self && setup); return game_new("task"); }

static int64_t now;
static int64_t sync_time(void *self) { assert(self); return now; }
static struct { void *level, *notes; int calls; } played;
static void stock_play(void *self, void *kind, struct key *key, void *level, void *notes, void *a, void *b, void *c, void *d, void *e, bool test, void *f, void *g, void *h, void *i, void *method) {
    assert(self == NUMBER(1) && kind == NUMBER(2) && key && a == NUMBER(3) && b == NUMBER(4) && c == NUMBER(5) && !d && e == NUMBER(6) && test && f == NUMBER(7) && g == NUMBER(8) && h == NUMBER(9) && i == NUMBER(10) && method == ANYTHING);
    // The game itself: the level has to be there, and to have this chart.
    assert(level), GAME("BeatmapLevel", "GetBeatmapKeys", (void *, BsMethod *), level, NULL);
    void *keys = AT(level, "BeatmapLevel", "_beatmapKeysCache", void *);
    bool there = false;
    for (uint64_t n = 0; n < BS_FIELD(uint64_t, keys, 0x18); n++) there |= BS_FIELD(void *, keys, 0x20 + 24 * n) == key->mode && BS_FIELD(int, keys, 0x20 + 24 * n + 8) == key->difficulty;
    if (!there) fprintf(stderr, "no chart: %s %d, %d charts\n", game_text(key->level), key->difficulty, (int)BS_FIELD(uint64_t, keys, 0x18));
    assert(there), played.level = level, played.notes = notes, played.calls++;
}
static int finished_times, cancelled_times, suggested_times, published, locked, missing_times, words_asked, room_now, lobby_times, fades;
static void stock_finished(void *self, void *user, void *results) { assert(self && user && results), finished_times++; }
static bool any_results(void *results) { return AT(results, "MultiplayerLevelCompletionResults", "_playerLevelEndState", int); }
static void stock_cancelled(void *self, void *user) { assert(self && user), cancelled_times++; }
static void stock_suggested(void *self, struct key key) { assert(self && key.mode && key.difficulty == 4), suggested_times++; }
static void publish(void *self, struct key *key) { assert(self && key->mode && key->difficulty == 4), published++; }
static void lock_start(void *self, int why) { assert(self && why == 4), locked++; }
static void stock_missing(void *self) { assert(self), missing_times++; }
static bool stock_unavailable(void *status, int *why) { assert(status); return *why = 9, false; }
static void *stock_words(int why) { words_asked++; return NUMBER(why); }
static int stock_reason(int code) { return code + 1; }
static bool numbers_agree = true;
static void *stock_hashed(void *id, int platform) { assert(id && platform == 4); return game_string(numbers_agree ? "ABCDEFGHIJKLMNOPQRSTUV" : "somebody"); }
static void *hash64(void *s) { assert(!strncmp(game_text(s), "PSN#", 4)); return game_string("ABCDEFGHIJKLMNOPQRSTUVWXYZ"); }
static void room_step(void *self, int step) { assert(self), room_now = step; }
static void lobby_opens(void *self) { assert(self), lobby_times++; }
static void fade_in(void *self) { assert(self), fades++; }

// Large rooms
static int seen, seen_me, films, films_done;
static void see(void *list) {
    void *items = items_of(list);
    seen = BS_FIELD(int, list, 0x18), seen_me = 0;
    for (int i = 0; i < seen; i++) seen_me += is_me(ITEM(items, i, void *));
}
static void stock_bind_intro(void *self) { see(AT(AT(self, INTRO, "_multiplayerPlayersManager", void *), PLACES, "_allActiveAtGameStartPlayers", void *)); }
static void stock_intro(void *self, float time, void *then) { assert(time == 1.5f && then == NUMBER(7)); GAME(INTRO, "BindTimeline", (void *, BsMethod *), self, NULL); }
static void stock_skip(void *self) { assert(self); }
static void stock_bind_outro(void *self) { see(AT(AT(self, "MultiplayerOutroAnimationController", "_multiplayerPlayersManager", void *), PLACES, "_allActiveAtGameStartPlayers", void *)); }
static void stock_rings(void *self, void *rings, bool mock, bool duel, void *results) { assert(self && !mock && duel && results == NUMBER(3)), seen = (int)BS_FIELD(uint64_t, rings, 0x18); }
static void stock_pyramid(void *self, void *results, void *from, void *over) { assert(self && from == NUMBER(1) && over == NUMBER(2)), see(results); }
static bool place_of(void *self, void *user, void **place) {
    void *entrance = game_new("entrance"), *film = game_new("film");
    assert(self && *game_text(user));
    AT(entrance, "MultiplayerConnectedPlayerIntroAnimator", "_introPlayableDirector", void *) = film, *place = game_new("place");
    return AT(*place, "MultiplayerConnectedPlayerFacade", "_introAnimator", void *) = entrance, films++, true;
}
static double film_length(void *film) { assert(film); return 4.25; }
static void film_time(void *film, double t) { assert(film && t == 4.25); }
static void film_show(void *film) { assert(film), films_done++; }
static int rings_stock;
static void stock_ring(void *self) { assert(self), rings_stock++; }
static int lines_on;
static void object_on(void *o, bool on) { assert(o); lines_on += on; }
static struct place3 line_at;
static struct turn4 line_turn;
static void set_place(void *o, struct place3 p) { assert(o), line_at = p; }
static void set_turn(void *o, struct turn4 t) { assert(o), line_turn = t; }
static struct place3 scaled;
static void set_scale(void *o, struct place3 s) { assert(o), scaled = s; }
static struct place3 get_place(void *o) { return AT(o, "test", "at", struct place3); }
static void *form_values;
static int form_players;
static void set_values(void *self, void *values) { assert(self), form_values = values; }
static void stock_create(void *self, int players, bool open) { assert(self && open), form_players = players; }
static struct form stock_form(void *self) { struct form f; assert(self), memset(&f, 0x11, sizeof(f)); return BS_FIELD(int, f.raw, 0x10) = 5, f; }
static float circle[2];
static void stock_lobby(void *self) { circle[0] = AT(self, "MultiplayerLobbyController", "_innerCircleRadius", float), circle[1] = AT(self, "MultiplayerLobbyController", "_minOuterCircleRadius", float); }
static float angle_of(int players, int layout) { assert(layout == 1); return 360.0f / (float)players; }
static float radius_of(float angle, float in) { assert(in == 1); return 1 / sinf(angle * 3.1415927f / 360) * 1.5f; }
static void *the_camera;
static void *camera(void) { return the_camera; }
static bool object_seen(void *o) { return o != NULL; }
static void *find_part(void *o, void *name) { assert(o && !strncmp(game_text(name), "MultiplayerLobbyEnvironment/", 28)); return o; }
static void stock_diff(void *self, int points) { assert(self && points == -5); }
static int poses_stock;
static void stock_pose(void *self, struct turn4 turn, struct place3 head, struct place3 left, struct place3 right, struct place3 *a, struct place3 *b, struct place3 *c) {
    assert(self && turn.w == 1 && head.x == 40 && left.x == 39 && right.z == 32), poses_stock++, *a = *b = *c = (struct place3){ 0, 0, 0 };
}
static struct place3 near_head(void *self, struct place3 hand, struct place3 head) { assert(self && head.x == 40 && head.y == 2 && head.z == 30); if (hand.x > head.x + 1) hand.x = head.x + 1; return hand; }
static void play_methods(void) {
    DEF("BeatmapLevel", "GetBeatmapKeys", 0, count_charts), DEF(SESSION_MANAGER, "LocalPlayerHasState", 1, i_have), DEF(PLAYER, "HasState", 1, player_has), DEF(LOADER, "Tick", 0, stock_tick), DEF(LOADER, "LoadBeatmapLevelDataAsync", 1, loads), DEF(SESSION_MANAGER, "get_syncTime", 0, sync_time);
    DEF("MenuTransitionsHelper", "StartMultiplayerLevel", 14, stock_play), DEF("MultiplayerLevelFinishedController", "HandleRpcLevelFinished", 2, stock_finished), DEF("MultiplayerLevelCompletionResults", "get_hasAnyResults", 0, any_results);
    DEF(LOBBY_STATE, "HandleMenuRpcManagerCancelledLevelStart", 1, stock_cancelled), DEF(LOBBY_FLOW, "HandleServerPlayerListViewControllerSelectSuggestedBeatmap", 1, stock_suggested), DEF("LobbyPlayersDataModel", "SetLocalPlayerBeatmapLevel", 1, publish);
    DEF(SETUP_VIEW, "SetStartGameEnabled", 1, lock_start), DEF(SETUP_VIEW, "SetPlayersMissingLevelText", 1, stock_missing), DEF("MultiplayerUnavailableReasonMethods", "TryGetMultiplayerUnavailableReason", 2, stock_unavailable);
    DEF("ConnectionFailedReasonMethods", "LocalizedKey", 1, stock_words), DEF("MultiplayerPlacementErrorCodeMethods", "ToConnectionFailedReason", 1, stock_reason), DEF("NetworkUtility", "GetHashedUserId", 2, stock_hashed), DEF("NetworkUtility", "GetHashBase64", 1, hash64);
    DEF("LobbyGameStateModel", "SetGameState", 1, room_step), DEF("MultiplayerLobbyController", "ActivateMultiplayerLobby", 0, stock_lobby), DEF("FadeInOutController", "FadeIn", 0, fade_in);
    DEF(INTRO, "BindTimeline", 0, stock_bind_intro), DEF(INTRO, "PlayIntroAnimation", 2, stock_intro), DEF(INTRO, "TransitionToAfterIntroAnimationState", 0, stock_skip), DEF("MultiplayerOutroAnimationController", "BindOutroTimeline", 0, stock_bind_outro);
    DEF("MultiplayerOutroAnimationController", "BindRingsAndAudio", 4, stock_rings), DEF("MultiplayerResultsPyramidView", "SetupResults", 3, stock_pyramid), DEF(PLACES, "TryGetConnectedPlayerController", 2, place_of);
    DEF("UnityEngine.Playables.PlayableDirector", "get_duration", 0, film_length), DEF("UnityEngine.Playables.PlayableDirector", "set_time", 1, film_time), DEF("UnityEngine.Playables.PlayableDirector", "Evaluate", 0, film_show), DEF(RING, "Resize", 0, stock_ring);
    DEF("UnityEngine.Component", "get_gameObject", 0, game_same), DEF("UnityEngine.Component", "get_transform", 0, game_same), DEF("UnityEngine.GameObject", "SetActive", 1, object_on), DEF("UnityEngine.Transform", "set_position", 1, set_place);
    DEF("UnityEngine.Transform", "set_rotation", 1, set_turn), DEF("UnityEngine.Transform", "set_localScale", 1, set_scale), DEF("UnityEngine.Transform", "get_position", 0, get_place), DEF("UnityEngine.Transform", "Find", 1, find_part);
    DEF("FormattedFloatListSettingsController", "set_values", 1, set_values), DEF("CreateServerFormController", "Setup", 2, stock_create), DEF("CreateServerFormController", "get_formData", 0, stock_form), DEF("UnityEngine.Camera", "get_main", 0, camera);
    DEF("MultiplayerPlayerPlacement", "GetAngleBetweenPlayersWithEvenAdjustment", 2, angle_of), DEF("MultiplayerPlayerPlacement", "GetOuterCircleRadius", 2, radius_of), DEF("UnityEngine.Behaviour", "get_isActiveAndEnabled", 0, object_seen), DEF(DIFF_TEXT, "AnimateScoreDiff", 1, stock_diff), DEF(POSE_LIMIT, "RestrictPose", 7, stock_pose), DEF(POSE_LIMIT, "LimitHandPositionRelativeToHead", 2, near_head);
}
#else
    {
        // The room has decided: only that difficulty counts.
#define SELECT(id, difficulty) GAME("MenuRpcManager", "InvokeSetSelectedBeatmap", (void *, void *, void *, BsMethod *), rpc, game_string("server"), new_key(id, difficulty), NULL)
#define ANSWER(id, status) CALL_(void, "MenuRpcManager", "SetIsEntitledToLevel", (void *, void *, int, BsMethod *), rpc, game_string(id), status, NULL)
#define SAYS(user, id, status) GAME("MenuRpcManager", "InvokeSetIsEntitledToLevel", (void *, void *, void *, int, BsMethod *), rpc, game_string(user), game_string(id), status, NULL)
#define STATE(name, on) GAME(SESSION_MANAGER, "SetLocalPlayerState", (void *, void *, bool, BsMethod *), session, game_string(name), on, NULL)
#define WANTED(expected) (assert(!strcmp(states, expected)), states[0] = 0)
        states[0] = 0, strcpy(local_state, WANTS);
        SELECT(HARD, 4), assert(STATUS_OF(HARD)->value.status == 1), SELECT(HARD, 3), assert(STATUS_OF(HARD)->value.status == 3), SELECT(LOCAL, 2), assert(STATUS_OF(LOCAL)->value.status == 1), SELECT(LOCAL, 4), assert(STATUS_OF(LOCAL)->value.status == 3);
        ANSWER(HARD, 1), assert(crossed_status == 3 && !strcmp(crossed, CUSTOM HASH_B)), SELECT(HARD, 4), ANSWER(HARD, 3), assert(crossed_status == 1), ANSWER("BeatSaber", 1), assert(crossed_status == 1), ANSWER("BeatSaber", 3), assert(crossed_status == 3);
        WANTED("");  // A room of friends: they are told, and nothing else happens.

        // IDs of songs that are not here: in the game's own list before the game sees them. Whatever they are.
#define ARRIVES(id) CALL_(void, KEY, "LiteNetLib.Utils.INetSerializable.Deserialize", (void *, void *, BsMethod *), new_key(id, 2), writer, NULL)
#define CHARTS_OF(id) charts_of(find_level(model, game_string(id)))
        assert(entries_of(by_id) == 1);  // The one that came with its name.
        ARRIVES(CUSTOM "0000111122223333444455556666777788889999"), ARRIVES("SongOfNextYear"), ARRIVES("BeatSaber"), ARRIVES(LOCAL), ARRIVES(CUSTOM HASH_A), ARRIVES(""), ARRIVES("Song\xE9");
        assert(entries_of(by_id) == 3 && find_level(model, game_string("SongOfNextYear")) && SAME(AT(find_level(model, game_string("SongOfNextYear")), "BeatmapLevel", "songName", void *), "Song SongOfNextYear"));
        assert(STATUS_OF("SongOfNextYear")->value.status == 1), ANSWER("SongOfNextYear", 3), assert(crossed_status == 1);
        assert(!strncmp(game_text(AT(LEVEL(CUSTOM HASH_C), "BeatmapLevel", "songName", void *)), "Far bSong", 9) && LEVEL(CUSTOM HASH_C) == find_level(model, game_string(CUSTOM HASH_C)));
        // With the chart that was picked, before the game shows the song. Every chart once, and only modes that this game has.
        assert(!CHARTS_OF("SongOfNextYear")), found_objects[4] = standard, ARRIVES("SongOfNextYear"), ARRIVES("SongOfNextYear"), assert(CHARTS_OF("SongOfNextYear") == 1 && g_chart[0].difficulty == 2 && !strcmp(g_chart[0].mode, "Standard"));
        CALL_(void, KEY, "LiteNetLib.Utils.INetSerializable.Deserialize", (void *, void *, BsMethod *), new_key("SongOfNextYear", 4), writer, NULL), assert(CHARTS_OF("SongOfNextYear") == 2);
        void *lawless = new_key("SongOfNextYear", 4);
        AT(lawless, KEY, "<beatmapCharacteristicSerializedName>k__BackingField", void *) = game_string("Lawless"), CALL_(void, KEY, "LiteNetLib.Utils.INetSerializable.Deserialize", (void *, void *, BsMethod *), lawless, writer, NULL), assert(CHARTS_OF("SongOfNextYear") == 2);
        ARRIVES(LOCAL), ARRIVES("BeatSaber"), assert(charts_of(all_songs[0]) == 2 && charts_of(all_songs[2]) == 2);  // The songs that are here stay as they are.
        for (int i = 0; i < 3 * OTHERS; i++) { char id[60]; snprintf(id, sizeof(id), CUSTOM "%040d", i), ARRIVES(id), ARRIVES("SongOfNextYear"); }
        assert(entries_of(by_id) == OTHERS && find_level(model, game_string("SongOfNextYear")));  // The one in use stays.
        receive(players, packet, n);  // Its name again, for later.
        // First without a name, and then somebody says it.
        ARRIVES(CUSTOM HASH_B "x"), strcpy(p.hash, "1234567812345678123456781234567812345678"), strcpy(p.name, "Named"), ARRIVES(CUSTOM "1234567812345678123456781234567812345678");
        assert(SAME(AT(LEVEL(CUSTOM "1234567812345678123456781234567812345678"), "BeatmapLevel", "songName", void *), "Custom song 12345678"));
        n = message(packet, &p), receive(players, packet, n), assert(SAME(AT(find_level(model, game_string(CUSTOM "1234567812345678123456781234567812345678")), "BeatmapLevel", "songName", void *), "Named"));
        assert(CHARTS_OF(CUSTOM "1234567812345678123456781234567812345678") == 1);  // The chart came before the name.

        // Strangers: a song that is not here must not hold them up.
        assert(!g_public), CALL_(void *, SESSIONS, "GetGameLiftPlayerSessionInfo", (void *, void *, void *, struct songs_asked, struct room_asked, void *, void *, void *, void *), provider, NUMBER(1), NUMBER(2),
            (struct songs_asked){ { 1, 2, 3, 4, 5 } }, (struct room_asked){ { 1, 2, 3, 4, 5, 6 } }, game_string(""), game_string(""), NUMBER(6), NUMBER(7)), assert(g_public);
        SELECT(LOCAL, 4), WANTED(""), SELECT(CUSTOM HASH_C, 2), WANTED("-" WANTS " "), ANSWER(CUSTOM HASH_C, 1), WANTED(""), STATE(WANTS, true), WANTED("-" WANTS " "), STATE("backgrounded", true), WANTED("+backgrounded ");
        SELECT(LOCAL, 4), WANTED("+" WANTS " "), SELECT("BeatSaber", 1), ANSWER("BeatSaber", 1), WANTED("-" WANTS " "), SELECT("BeatSaber", 1), WANTED(""), GAME("MenuRpcManager", "InvokeClearSelectedBeatmap", (void *, void *, BsMethod *), rpc, rpc, NULL), WANTED("+" WANTS " ");
        SELECT("BeatSaber", 1), WANTED("-" WANTS " "), ANSWER("BeatSaber", 3), WANTED("+" WANTS " ");  // Bought in the meantime.
        local_state[0] = 0, SELECT(CUSTOM HASH_C, 2), WANTED(""), SELECT(LOCAL, 4), WANTED(""), SELECT(CUSTOM HASH_C, 2), STATE(WANTS, true), WANTED("-" WANTS " "), SELECT(LOCAL, 4), WANTED("+" WANTS " ");
        SELECT(CUSTOM HASH_C, 2), STATE(WANTS, true), STATE(WANTS, false), WANTED("-" WANTS " -" WANTS " "), SELECT(LOCAL, 4), WANTED("");  // Watching is the player's own choice now.
        strcpy(local_state, WANTS), g_public = false;
        memset(entries, 0, sizeof(entries)), ARRIVES("SongOfNextYear"), assert(entries_of(by_id) == 1), ARRIVES(CUSTOM HASH_C);  // The game has loaded its list again.

        // Loading, and waiting until everyone has the song.
        void *loader = game_new("loader"), *setup = AT(loader, LOADER, "_gameplaySetupData", void *) = game_new("setup"), *four[4] = { new_player("me", ""), new_player("a", WANTS), new_player("b", ""), new_player("c", WANTS) }, *room = game_array(NULL, 8);
        for (int i = 0; i < 4; i++) ITEM(room, i, void *) = four[i];
        AT(loader, LOADER, "_multiplayerSessionManager", void *) = session, AT(session, SESSION_MANAGER, "_connectedPlayers", void *) = list_of(room, 4), real_notes = game_new("notes");
        struct key *k = &AT(setup, "LevelGameplaySetupData", "_beatmapKey", struct key);
#define TICK() (ticks = 0, crossed[0] = 0, GAME(LOADER, "Tick", (void *, BsMethod *), loader, NULL), ticks)
#define STEP AT(loader, LOADER, "_loaderState", int)
#define NOTES AT(loader, LOADER, "_beatmapLevelData", void *)
#define LOADS(id, hard) (STEP = 1, NOTES = NULL, AT(loader, LOADER, "_getBeatmapLevelResultTask", void *) = game_new("task"), *k = (struct key){ standard, hard, game_string(id) }, TICK())
        assert(TICK() == 1 && !crossed[0]);  // Nothing to load.
        assert(LOADS(LOCAL, 4) == 1 && STEP == 2 && NOTES == real_notes && crossed_status == 3 && !strcmp(crossed, CUSTOM HASH_A));
        AT(loader, LOADER, "_startTime", int64_t) = 100, now = 50, assert(TICK() == 1 && !crossed[0]), now = 100, assert(!TICK()), SAYS("a", CUSTOM HASH_A, 3), assert(!TICK()), SAYS("c", CUSTOM HASH_B, 3), assert(!TICK()), SAYS("c", CUSTOM HASH_A, 1), assert(!TICK());
        SAYS("c", CUSTOM HASH_A, 3), assert(TICK() == 1), SAYS("c", CUSTOM HASH_A, 2), assert(!TICK()), STATES(four[3]) = game_string(WANTS " in_gameplay"), assert(TICK() == 1), STATES(four[3]) = game_string(WANTS " backgrounded"), assert(TICK() == 1);
        STATES(four[3]) = game_string(WANTS), AT(four[3], PLAYER, "_isConnectionOwner", bool) = true, assert(TICK() == 1), AT(four[3], PLAYER, "_isConnectionOwner", bool) = false, STATES(four[3]) = game_string(""), assert(TICK() == 1);
        assert(LOADS(HARD, 4) == 1 && !NOTES && crossed_status == 1), assert(LOADS(HARD, 3) == 1 && NOTES && crossed_status == 3), assert(LOADS("BeatSaber", 1) == 1 && NOTES && crossed_status == 3 && !strcmp(crossed, "BeatSaber"));
        assert(LOADS(CUSTOM HASH_C, 2) == 1 && STEP == 2 && !NOTES && crossed_status == 1 && !strcmp(crossed, CUSTOM HASH_C)), assert(LOADS("SongOfNextYear", 2) == 1 && !NOTES && crossed_status == 1);
        *k = (struct key){ NULL, 2, game_string(LOCAL) }, STEP = 2, assert(!TICK()), *k = (struct key){ standard, 2, NULL }, assert(!TICK());

        // Strangers in the middle of a countdown: nobody said which song was picked.
        states[0] = 0, g_public = true, assert(LOADS(LOCAL, 4) == 1), WANTED(""), assert(LOADS(CUSTOM HASH_C, 2) == 1), WANTED("-" WANTS " "), assert(LOADS(CUSTOM HASH_C, 2) == 1), WANTED(""), assert(LOADS(LOCAL, 4) == 1), WANTED("+" WANTS " "), g_public = false, assert(LOADS(CUSTOM HASH_C, 2) == 1), WANTED("");

#define PLAYS(id, hard, notes) (played.calls = 0, GAME("MenuTransitionsHelper", "StartMultiplayerLevel", (void *, void *, struct key *, void *, void *, void *, void *, void *, void *, void *, bool, void *, void *, void *, void *, BsMethod *), NUMBER(1), NUMBER(2), \
        &(struct key){ standard, hard, game_string(id) }, find_level(model, game_string(id)), notes, NUMBER(3), NUMBER(4), NUMBER(5), NULL, NUMBER(6), true, NUMBER(7), NUMBER(8), NUMBER(9), NUMBER(10), ANYTHING), played.calls)
        // With Song Downloader: a song that is not here is on its way as soon as the room picks it. The room hears "not yet" (2), and the player takes part.
#define NEW "bsd_additive_00000000000000000000000c"
#define HASH_N "ABCDEF0123456789ABCDEF0123456789ABCDEF01"
#define COMES(level, hash, index) (song_file(level, hash, false), all_songs[index] = new_level_of_game(level, "New"), songs_added++, map_now.step = ORB_MAP_READY)
        AT(loader, LOADER, "_startTime", int64_t) = 1000, now = 500, g_public = maps_work = true, states[0] = 0;
        ARRIVES(CUSTOM HASH_N), assert(STATUS_OF(CUSTOM HASH_N)->value.status == 2 && !maps_wanted);  // Asking is not picking.
        SELECT(CUSTOM HASH_N, 4), assert(maps_wanted == 1 && !strcmp(map_asked, HASH_N)), ANSWER(CUSTOM HASH_N, 1), assert(crossed_status == 2), WANTED("");
        map_now.step = ORB_MAP_LOADING, STEP = 0, assert(TICK() == 1 && !crossed[0]);
        memset(entries, 0, sizeof(entries)), COMES(NEW, HASH_N, 3), TICK(), assert(crossed_status == 3 && !strcmp(crossed, CUSTOM HASH_N) && !strcmp(g_room.level, NEW) && entries_of(by_id) > 0), WANTED("");  // The stand-ins are in the new list, too.
        assert(TICK() == 1 && !crossed[0] && STATUS_OF(CUSTOM HASH_N)->value.status == 3 && STATUS_OF(NEW)->value.status == 3 && SAME(inside(game_string(CUSTOM HASH_N)), NEW) && maps_wanted == 1);
        SELECT(CUSTOM HASH_N, 4), assert(maps_wanted == 1), WANTED("");
        SAYS("a", CUSTOM HASH_N, 3), SAYS("c", NEW, 3), assert(status_of("a", NEW) == 3 && status_of("c", CUSTOM HASH_N) == 3);
        // The game can still know it by its other ID.
        assert(PLAYS(CUSTOM HASH_N, 4, real_notes) == 1 && played.level == all_songs[3] && played.notes == real_notes), WANTED("");

        // It comes during the countdown, or while the others wait. The game says that it still loads, once.
#define NEXT "bsd_additive_00000000000000000000000d"
#define HASH_M "BBBBBB0123456789ABCDEF0123456789ABCDEF01"
        ARRIVES(CUSTOM HASH_M), AT(loader, LOADER, "stillDownloadingSongEvent", void *) = still_loads = game_new("Action"), AT(loader, LOADER, "_stillDownloadingCalled", bool) = false;
        SELECT(CUSTOM HASH_M, 4), assert(maps_wanted == 2 && !LOADS(CUSTOM HASH_M, 4) && STEP == 1 && !still_said), now = 1001, assert(!TICK() && still_said == 1 && !TICK() && still_said == 1 && !crossed[0]);
        now = 20000, map_now.step = ORB_MAP_CONVERTING, assert(!TICK()), COMES(NEXT, HASH_M, 4), assert(TICK() == 1 && STEP == 2 && NOTES == real_notes && SAME(k->level, NEXT) && crossed_status == 3 && !strcmp(crossed, CUSTOM HASH_M)), WANTED("");

        // Too slow: the player watches before the server throws them out. Also among friends.
        all_songs[4] = NULL, map_asked[0] = 0;
#define HASH_S "CCCCCC0123456789ABCDEF0123456789ABCDEF01"
        for (int friends = 0; friends < 2; friends++) {
            g_public = !friends, ARRIVES(CUSTOM HASH_S), now = 0, SELECT(CUSTOM HASH_S, 4), WANTED(""), assert(!LOADS(CUSTOM HASH_S, 4)), now = 21000, assert(!TICK()), WANTED("");
            now = 21001, assert(TICK() == 1 && STEP == 2 && !NOTES && crossed_status == 1 && strstr(game_log, "takes too long")), WANTED("-" WANTS " "), SELECT(LOCAL, 4), WANTED("+" WANTS " ");
        }
        // It fails, before the start and during it. What may work later is asked for again when the room picks it again, but not in every frame.
        g_public = true, now = 0, SELECT(CUSTOM HASH_S, 4), map_now.step = ORB_MAP_FAILED, map_now.again = true, strcpy(map_now.why, "No."), STEP = 0, TICK(), assert(crossed_status == 1 && strstr(game_log, "does not come: No.")), WANTED("-" WANTS " ");
        maps_wanted = 0, SELECT(CUSTOM HASH_S, 4), assert(maps_wanted == 1 && map_now.step == ORB_MAP_WAITING), WANTED("+" WANTS " "), assert(!LOADS(CUSTOM HASH_S, 4)), maps_wanted = 0;
        map_now.step = ORB_MAP_FAILED, map_now.again = false, assert(TICK() == 1 && !NOTES && crossed_status == 1 && !maps_wanted), WANTED("-" WANTS " "), assert(STATUS_OF(CUSTOM HASH_S)->value.status == 1);
        SELECT(CUSTOM HASH_S, 4), assert(!maps_wanted), WANTED("");
        // Saved, but the game does not show it.
        map_now = (struct orb_map){ .step = ORB_MAP_READY }, assert(LOADS(CUSTOM HASH_S, 4) == 1 && !NOTES && crossed_status == 1), WANTED("");
        // No room for one more.
        map_asked[0] = 0, maps_full = true, SELECT(CUSTOM HASH_S, 4), WANTED(""), assert(LOADS(CUSTOM HASH_S, 4) == 1 && !NOTES && crossed_status == 1), maps_full = false;

        // Whoever picked it says that this difficulty needs a mod. The other one does not.
#define HASH_D "DDDDDD0123456789ABCDEF0123456789ABCDEF01"
        static struct picked wild;
        strcpy(wild.hash, HASH_D), strcpy(wild.name, "Wild"), strcpy(wild.mode, "Standard"), wild.styles = 2, wild.style[0].difficulty = 3, wild.style[1].difficulty = 4, wild.style[0].needs = 1, wild.style[1].needs = 2;
        wild.style[0].need[0] = wild.style[1].need[0] = "Chroma", wild.style[1].need[1] = "Noodle Extensions";
        n = message(packet, &wild), receive(players, packet, n), assert(other_of(CUSTOM HASH_D)->song.needs_mods == 16), maps_wanted = 0;
        SELECT(CUSTOM HASH_D, 4), assert(!maps_wanted && STATUS_OF(CUSTOM HASH_D)->value.status == 1), WANTED(""), SELECT(CUSTOM HASH_D, 3), assert(maps_wanted == 1 && STATUS_OF(CUSTOM HASH_D)->value.status == 2), WANTED("+" WANTS " ");
        // With that mod it can be played and fetched, as on PC and Quest. Another mod does not help.
        {
            const unsigned before = songs_work;
#define HASH_Q "EEEEEE0123456789ABCDEF0123456789ABCDEF01"
            assert(!before && !met("Noodle Extensions") && met("Chroma") && met("") && !met("Vivify") && !met("Noodle"));
            songs_work = 2, assert(!met("Noodle Extensions") && met("Mapping Extensions") && met("MappingExtensions-Extra Note Angles"));
            songs_work = 1, assert(met("Noodle Extensions") && !met("Mapping Extensions"));
            SELECT(HARD, 4), assert(STATUS_OF(HARD)->value.status == 3 && LOADS(HARD, 4) == 1 && NOTES && crossed_status == 3);
            strcpy(wild.hash, HASH_Q), n = message(packet, &wild), receive(players, packet, n), assert(!other_of(CUSTOM HASH_Q)->song.needs_mods);
            map_asked[0] = 0, maps_wanted = 0, SELECT(CUSTOM HASH_Q, 4), assert(maps_wanted == 1 && STATUS_OF(CUSTOM HASH_Q)->value.status == 2), WANTED("");
            songs_work = before, map_asked[0] = 0, SELECT(HARD, 4), assert(STATUS_OF(HARD)->value.status == 1), WANTED("-" WANTS " ");
            SELECT(CUSTOM HASH_D, 3), WANTED("+" WANTS " "), maps_wanted = 1;
        }
        // The player does not want it, or the mod does not work.
        fetching.now = 0, SELECT(CUSTOM HASH_D, 3), WANTED("-" WANTS " "), fetching.now = 1, maps_work = false, SELECT(CUSTOM HASH_D, 3), WANTED(""), assert(maps_wanted == 1), SELECT(LOCAL, 4), WANTED("+" WANTS " ");
        g_public = false, now = 100, all_songs[3] = NULL, g_fetch[0] = 0;

        // The start. The game must get a song with this chart in every case.
        assert(PLAYS(LOCAL, 4, real_notes) == 1 && played.level == all_songs[0] && played.notes == real_notes);
        void *charts = AT(all_songs[0], "BeatmapLevel", "_beatmapKeysCache", void *);
        assert(PLAYS(LOCAL, 1, real_notes) == 1 && played.level != all_songs[0] && !played.notes && SAME(AT(played.level, "BeatmapLevel", "songName", void *), "Song") && AT(all_songs[0], "BeatmapLevel", "_beatmapKeysCache", void *) == charts && BS_FIELD(uint64_t, charts, 0x18) == 2);
        assert(PLAYS(CUSTOM HASH_C, 2, NULL) == 1 && played.level == LEVEL(CUSTOM HASH_C) && !played.notes), assert(PLAYS(CUSTOM HASH_C, 3, NULL) == 1 && played.level == LEVEL(CUSTOM HASH_C)), assert(PLAYS(CUSTOM HASH_C, 3, NULL) == 1);
        assert(PLAYS(CUSTOM "9999999999999999999999999999999999999999", 0, NULL) == 1 && !played.notes), assert(PLAYS("NeverHeardOf", 0, NULL) == 1), assert(PLAYS("", 0, NULL) == 1), assert(PLAYS("\xE9\xE8", 0, NULL) == 1), assert(PLAYS("BeatSaber", 0, real_notes) == 1 && !played.notes);
        // Without notes the player watches, also among friends. With the next song they take part again.
        WANTED("-" WANTS " "), SELECT(CUSTOM HASH_C, 2), WANTED("+" WANTS " "), assert(PLAYS(LOCAL, 4, real_notes) == 1), WANTED(""), assert(PLAYS(LOCAL, 4, NULL) == 1), WANTED("-" WANTS " "), SELECT(LOCAL, 4), WANTED("+" WANTS " ");
        assert(PLAYS("BeatSaber", 3, real_notes) == 1 && played.notes);

        // The results of the others.
        void *finished = game_new("finished"), *others = AT(finished, "MultiplayerLevelFinishedController", "_otherPlayersCompletionResults", void *) = game_new("others"), *results = game_new("results"), *data = game_new("data");
#define FINISHED() GAME("MultiplayerLevelFinishedController", "HandleRpcLevelFinished", (void *, void *, void *, BsMethod *), finished, game_string("a"), results, NULL)
        AT(finished, "MultiplayerLevelFinishedController", "_beatmapBasicData", void *) = data, AT(data, "BeatmapBasicData", "notesCount", int) = 100, AT(results, "MultiplayerLevelCompletionResults", "_playerLevelEndState", int) = 1;
        FINISHED(), assert(finished_times == 1 && !entries_of(others)), AT(data, "BeatmapBasicData", "notesCount", int) = 0, FINISHED(), assert(finished_times == 1 && entry(others, "a")->value == results);
        AT(data, "BeatmapBasicData", "notesCount", int) = 100, assert(PLAYS(LOCAL, 4, real_notes) == 1), memset(entry(others, "a"), 0, sizeof(struct entry)), FINISHED(), assert(finished_times == 1 && entry(others, "a"));
        AT(results, "MultiplayerLevelCompletionResults", "_playerLevelEndState", int) = 0, FINISHED(), assert(finished_times == 2);

        // Too late for a song.
        void *lobby = game_new("lobby state"), *steps = AT(lobby, LOBBY_STATE, "_lobbyGameStateModel", void *) = game_new("steps"), *flow = found_objects[1] = game_new(LOBBY_FLOW), *stage = AT(flow, LOBBY_FLOW, "_multiplayerLobbyController", void *) = game_new("stage");
        AT(lobby, LOBBY_STATE, "_multiplayerSessionManager", void *) = session, AT(session, SESSION_MANAGER, "<connectionOwner>k__BackingField", void *) = new_player("server", ""), AT(flow, LOBBY_FLOW, "_fadeInOutController", void *) = game_new("fade"), AT(flow, "HMUI.FlowCoordinator", "_isActivated", bool) = true;
        AT(flow, LOBBY_FLOW, "_lobbyGameStateController", void *) = lobby, AT(lobby, LOBBY_STATE, "_state", int) = 1, AT(steps, "LobbyGameStateModel", "_gameState", int) = 2;
#define CANCELLED(by) (room_now = fades = cancelled_times = 0, GAME(LOBBY_STATE, "HandleMenuRpcManagerCancelledLevelStart", (void *, void *, BsMethod *), lobby, game_string(by), NULL), assert(cancelled_times == 1), fades)
        assert(CANCELLED("server") == 1 && room_now == 1 && AT(stage, "MultiplayerLobbyController", "_innerCircleRadius", float) == 0), assert(!CANCELLED("a")), AT(lobby, LOBBY_STATE, "<levelStartInitiated>k__BackingField", bool) = true, assert(!CANCELLED("server") && !room_now);
        AT(lobby, LOBBY_STATE, "<levelStartInitiated>k__BackingField", bool) = false, AT(flow, LOBBY_FLOW, "_lobbyGameStateController", void *) = NULL, assert(!CANCELLED("server"));

        // The lobby and its messages.
        void *view = game_new("view"), *button = AT(view, SETUP_VIEW, "_startGameReadyButton", void *) = game_new("button");
        AT(flow, LOBBY_FLOW, "_lobbyPlayersDataModel", void *) = game_new("LobbyPlayersDataModel");
#define SUGGESTED(id) GAME(LOBBY_FLOW, "HandleServerPlayerListViewControllerSelectSuggestedBeatmap", (void *, struct key, BsMethod *), flow, (struct key){ standard, 4, game_string(id) }, NULL)
        SUGGESTED(LOCAL), assert(suggested_times == 1 && !published), SUGGESTED(CUSTOM HASH_C), assert(suggested_times == 1 && published == 1);
#define MISSING(names) GAME(SETUP_VIEW, "SetPlayersMissingLevelText", (void *, void *, BsMethod *), view, game_string(names), NULL)
        MISSING("Kai"), assert(!locked), AT(button, "UnityEngine.UI.Selectable", "m_Interactable", bool) = true, MISSING(""), assert(!locked), MISSING("Kai"), assert(locked == 1 && missing_times == 3);
        int why = 0;
        assert(CALL_(bool, "MultiplayerUnavailableReasonMethods", "TryGetMultiplayerUnavailableReason", (void *, int *, BsMethod *), NULL, &why, NULL) && why == 1), assert(!CALL_(bool, "MultiplayerUnavailableReasonMethods", "TryGetMultiplayerUnavailableReason", (void *, int *, BsMethod *), view, &why, NULL) && why == 9);
        for (int i = 50; i < 53; i++) assert(!strncmp(game_text(CALL_(void *, "ConnectionFailedReasonMethods", "LocalizedKey", (int, BsMethod *), i, NULL)), "Game Version ", 13));
        assert(CALL_(void *, "ConnectionFailedReasonMethods", "LocalizedKey", (int, BsMethod *), 5, NULL) == NUMBER(5) && CALL_(int, "MultiplayerPlacementErrorCodeMethods", "ToConnectionFailedReason", (int, BsMethod *), 51, NULL) == 51);
        assert(CALL_(int, "MultiplayerPlacementErrorCodeMethods", "ToConnectionFailedReason", (int, BsMethod *), 4, NULL) == 5);
        g_public = true, assert(!strncmp(game_text(CALL_(void *, "ConnectionFailedReasonMethods", "LocalizedKey", (int, BsMethod *), 5, NULL)), "The room did not", 16)), g_public = false;
#define HASHED(id) game_text(CALL_(void *, "NetworkUtility", "GetHashedUserId", (void *, int, BsMethod *), game_string(id), 4, NULL))
        assert(!strcmp(HASHED(number), "ABCDEFGHIJKLMNOPQRSTUV")), numbers_agree = false, assert(!strcmp(HASHED(number), "ABCDEFGHIJKLMNOPQRSTUV") && !strcmp(HASHED("another"), "somebody"));

        // How often to send: only the room decides that.
        void *poses = found_objects[2] = game_new("NodePoseSyncStateManager"), *points = found_objects[3] = game_new("ScoreSyncStateManager");
#define RATE(of, name) ORB_FIELD(int64_t, ORB_FIELD(void *, ORB_FIELD(void *, of, game_field("any", "_localState")), game_field("any", "_stateBuffer")), game_field("any", name))
        for (int i = 2; i < 4; i++) ORB_FIELD(void *, found_objects[i], game_field("any", "_localState")) = game_new("state"), ORB_FIELD(void *, ORB_FIELD(void *, found_objects[i], game_field("any", "_localState")), game_field("any", "_stateBuffer")) = game_new("buffer");
        uint8_t rates[] = "\0\0\0\x22\7\144\31\0\0\0MpNodePoseSyncStatePacket\24\x90\3\0";
        rates[3] = 2 + 4 + 25 + 3, rates[0] = 3, receive(players, rates, sizeof(rates) - 2), assert(!RATE(poses, "_deltaUpdateFrequency")), rates[0] = 0;
        receive(players, rates, sizeof(rates) - 2), assert(RATE(poses, "_deltaUpdateFrequency") == 20 && RATE(poses, "_fullStateUpdateFrequency") == 400 && !RATE(points, "_deltaUpdateFrequency"));
        memcpy(rates + 6, "\26\0\0\0MpScoreSyncStatePacket\36\x90\3", 29), rates[3] = 2 + 4 + 22 + 3, receive(players, rates, 4 + 2 + 4 + 22 + 3), assert(RATE(points, "_deltaUpdateFrequency") == 30 && RATE(points, "_fullStateUpdateFrequency") == 400);
        rates[32] = 0, receive(players, rates, 4 + 2 + 4 + 22 + 3), assert(RATE(points, "_deltaUpdateFrequency") == 30);  // Never without a pause.

        // More than five players. The game's own lists are whole again afterwards.
        for (int large = 0; large < 2; large++) {
            const int people = large ? 9 : 5, me = large ? 7 : 4;
            void *each = game_array("GameObject[]", 12), *places = game_new("places"), *intro = game_new("intro"), *outro = game_new("outro"), *was[9];
            for (int i = 0; i < people; i++) { char id[8]; snprintf(id, sizeof(id), "p%d", i), was[i] = ITEM(each, i, void *) = new_player(i == me ? "me" : id, WANTS); }
            void *list = AT(places, PLACES, "_allActiveAtGameStartPlayers", void *) = list_of(each, people);
            AT(intro, INTRO, "_multiplayerPlayersManager", void *) = AT(outro, "MultiplayerOutroAnimationController", "_multiplayerPlayersManager", void *) = places, films = films_done = 0;
#define WHOLE() (memcmp(&ITEM(each, 0, void *), was, sizeof(void *) * (size_t)people) == 0 && BS_FIELD(int, list, 0x18) == people)
            GAME(INTRO, "PlayIntroAnimation", (void *, float, void *, BsMethod *), intro, 1.5f, NUMBER(7), NULL), assert(seen == 5 && seen_me == 1 && WHOLE() && films == (large ? 4 : 0) && films_done == films);
            GAME(INTRO, "TransitionToAfterIntroAnimationState", (void *, BsMethod *), intro, NULL), assert(films_done == (large ? 8 : 0));
            GAME("MultiplayerOutroAnimationController", "BindOutroTimeline", (void *, BsMethod *), outro, NULL), assert(seen == (large ? 4 : 5) && WHOLE());
            GAME("MultiplayerOutroAnimationController", "BindRingsAndAudio", (void *, void *, bool, bool, void *, BsMethod *), outro, each, false, true, NUMBER(3), NULL), assert(seen == 5 && BS_FIELD(uint64_t, each, 0x18) == 12);
            GAME("MultiplayerResultsPyramidView", "SetupResults", (void *, void *, void *, void *, BsMethod *), outro, list, NUMBER(1), NUMBER(2), NULL), assert(seen == 5 && WHOLE());
            // Lights around the centre: six groups of two.
            void *ring = game_new("ring"), *layout = AT(ring, RING, "_layoutProvider", void *) = game_new("layout"), *lines = AT(ring, RING, "_horizontalLines", void *) = game_array(NULL, 12), *rows = AT(ring, RING, "_verticalLinePositions", void *) = game_array(NULL, 2);
            for (int i = 0; i < 12; i++) ITEM(lines, i, void *) = game_new("line");
            ITEM(rows, 0, float) = 0, ITEM(rows, 1, float) = 2, AT(AT(ring, RING, "_centerResizeController", void *) = game_new("size"), "MultiplayerCenterResizeController", "<edgeDistanceFromCenter>k__BackingField", float) = 10;
            AT(AT(ring, RING, "_beatmapObjectSpawnCenter", void *) = game_new("middle"), "BeatmapObjectSpawnCenter", "_spawnCenterDistance", float) = 30, AT(layout, "MultiplayerLayoutProvider", "<activePlayerSpotsCount>k__BackingField", int) = people;
            rings_stock = lines_on = 0, GAME(RING, "Resize", (void *, BsMethod *), ring, NULL), assert(rings_stock == !large && lines_on == (large ? 12 : 0));
            const float dx = line_at.x, dz = line_at.z - 30;
            assert(!large || (fabsf(sqrtf(dx * dx + dz * dz) - 10) < 0.001f && line_at.y == 2 && fabsf(line_turn.x * line_turn.x + line_turn.y * line_turn.y + line_turn.z * line_turn.z + line_turn.w * line_turn.w - 1) < 0.001f));
            // The circle in the lobby, for a small room before and after a large one.
            void *circles = game_new("circles"), *middle = AT(circles, "MultiplayerLobbyController", "_multiplayerLobbyCenterStageManager", void *) = game_new("middle"), *rules = AT(middle, "MultiplayerLobbyCenterStageManager", "_lobbyStateDataModel", void *) = game_new("LobbyStateDataModel");
            AT(circles, "MultiplayerLobbyController", "_menuEnvironmentManager", void *) = game_new("around");
            for (int most = 5; most <= 20 * large; most += 15) {
                AT(circles, "MultiplayerLobbyController", "_innerCircleRadius", float) = 0.75f, AT(circles, "MultiplayerLobbyController", "_minOuterCircleRadius", float) = 4, AT(rules, "LobbyStateDataModel", "_configuration", int) = most;
                scaled.x = 0, GAME("MultiplayerLobbyController", "ActivateMultiplayerLobby", (void *, BsMethod *), circles, NULL);
                assert(most == 5 ? circle[0] == 0.75f && circle[1] == 4 && scaled.x == 0 : circle[0] == 1 && circle[1] == 4.4f && scaled.x > 2 && scaled.x < 2.3f);
            }
        }
        // A new room of any size that the server allows.
        void *creates = game_new("create"), *numbers = AT(creates, "CreateServerFormController", "_maxPlayersList", void *) = game_new("numbers");
        GAME("CreateServerFormController", "Setup", (void *, int, bool, BsMethod *), creates, 99, true, NULL), assert(form_players == 20 && BS_FIELD(uint64_t, form_values, 0x18) == 19 && ITEM(form_values, 0, float) == 2 && ITEM(form_values, 18, float) == 20);
        AT(numbers, "FormattedFloatListSettingsController", "_value", float) = 12;
        struct form form = CALL_(struct form, "CreateServerFormController", "get_formData", (void *, BsMethod *), creates, NULL);
        assert(BS_FIELD(int, form.raw, 0x10) == 12 && form.raw[0x4F] == 0x11 && form.raw[0] == 0x11);
        // A panel that stands to the right of you: it turns there.
        void *panel = game_new("panel");
        the_camera = game_new("camera"), AT(panel, "test", "at", struct place3) = (struct place3){ 5, 1, 0 }, AT(panel, DIFF_TEXT, "_useAutomaticLeadPlayerSelection", bool) = true, AT(panel, DIFF_TEXT, "_connectedPlayer", void *) = new_player("a", "");
#define DIFFERENCE() (line_turn.w = 9, GAME(DIFF_TEXT, "AnimateScoreDiff", (void *, int, BsMethod *), panel, -5, NULL), line_turn.w)
        assert(fabsf(DIFFERENCE() - 1) < 0.001f), AT(panel, "test", "at", struct place3) = (struct place3){ 0, 1, 5 }, assert(fabsf(DIFFERENCE() - 0.7071f) < 0.001f && line_turn.y < 0), AT(panel, DIFF_TEXT, "_connectedPlayer", void *) = four[0], assert(DIFFERENCE() == 9);
        // An avatar goes where its player is, with its hands not farther from the head than arms are long.
        struct place3 moved[3] = { { 0, 0, 0 } };
#define POSE() GAME(POSE_LIMIT, "RestrictPose", (void *, struct turn4, struct place3, struct place3, struct place3, struct place3 *, struct place3 *, struct place3 *, BsMethod *), NUMBER(1), \
        (struct turn4){ 0, 0, 0, 1 }, (struct place3){ 40, 2, 30 }, (struct place3){ 39, 1, 31 }, (struct place3){ 90, 1, 32 }, &moved[0], &moved[1], &moved[2], NULL)
        POSE(), assert(!poses_stock && moved[0].x == 40 && moved[0].y == 2 && moved[0].z == 30 && moved[1].x == 39 && moved[1].z == 31 && moved[2].x == 41 && moved[2].y == 1 && moved[2].z == 32);
        g_inside = false, POSE(), assert(poses_stock == 1 && moved[0].x == 0), g_inside = true;
        SELECT("BeatSaber", 1), FLUSH(), LEVEL(LOCAL);
    }
#endif
