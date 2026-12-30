// The song in a room: waiting for each other, taking part without the song, the results of the others, late arrivals, and rooms with more than five players.
// Each of these follows a part of MultiplayerCore for Quest (EnderdracheLP/MultiplayerCore.Quest ead38e4, MIT, LICENSE.upstream): MpLevelLoader, NoLevelSpectatorHook,
// MultiplayerLevelFinishedControllerHook, LateJoinCancellationHook, SuggestedBeatmapHook, CustomLevelHooks, MultiplayerUnavailableReasonHooks, the two managers of
// NodePoseSyncState and ScoreSyncState, IntroAnimationHooks, SkippedIntroHook, OutroAnimationHooks, PlayerCountHooks, CenterRingLightsHook, ScoreDiffFacingHook and AvatarClampHooks.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <math.h>

#define LOADER "MultiplayerLevelLoader"
#define LOBBY_STATE "LobbyGameStateController"
#define LOBBY_FLOW "GameServerLobbyFlowCoordinator"
#define SETUP_VIEW "LobbySetupViewController"
#define PLACES "MultiplayerPlayersManager"
#define INTRO "MultiplayerIntroAnimationController"
#define RING "MultiplayerLocalActiveCenterRingLightsController"
#define DIFF_TEXT "MultiplayerScoreDiffText"
#define POSE_LIMIT "BeatSaber.AvatarCore.LimitAvatarPoseRestriction"
#define PLAY_FIELDS(X) \
    X(step, LOADER, "_loaderState") X(loading, LOADER, "_getBeatmapLevelResultTask") X(setup, LOADER, "_gameplaySetupData") X(notes, LOADER, "_beatmapLevelData") X(start_time, LOADER, "_startTime") \
    X(still_loads, LOADER, "stillDownloadingSongEvent") X(said_it, LOADER, "_stillDownloadingCalled") \
    X(loader_session, LOADER, "_multiplayerSessionManager") X(setup_key, "LevelGameplaySetupData", "_beatmapKey") \
    X(finished_data, "MultiplayerLevelFinishedController", "_beatmapBasicData") X(finished_others, "MultiplayerLevelFinishedController", "_otherPlayersCompletionResults") X(note_count, "BeatmapBasicData", "notesCount") \
    X(lobby_model, LOBBY_STATE, "_lobbyGameStateModel") X(lobby_session, LOBBY_STATE, "_multiplayerSessionManager") X(lobby_started, LOBBY_STATE, "<levelStartInitiated>k__BackingField") X(lobby_step, LOBBY_STATE, "_state") \
    X(room_step, "LobbyGameStateModel", "_gameState") X(flow_state, LOBBY_FLOW, "_lobbyGameStateController") X(flow_lobby, LOBBY_FLOW, "_multiplayerLobbyController") X(flow_fade, LOBBY_FLOW, "_fadeInOutController") \
    X(flow_players, LOBBY_FLOW, "_lobbyPlayersDataModel") X(flow_on, "HMUI.FlowCoordinator", "_isActivated") X(lobby_on, "MultiplayerLobbyController", "<lobbyActivated>k__BackingField") \
    X(start_button, SETUP_VIEW, "_startGameReadyButton") X(usable, "UnityEngine.UI.Selectable", "m_Interactable")
#define PLAY_METHODS(X) \
    X(load, LOADER, "LoadBeatmapLevelDataAsync", 1) X(sync_time, SESSION_MANAGER, "get_syncTime", 0) X(any_results, "MultiplayerLevelCompletionResults", "get_hasAnyResults", 0) \
    X(room_step, "LobbyGameStateModel", "SetGameState", 1) X(lobby_on, "MultiplayerLobbyController", "ActivateMultiplayerLobby", 0) X(fade_in, "FadeInOutController", "FadeIn", 0) \
    X(publish, "LobbyPlayersDataModel", "SetLocalPlayerBeatmapLevel", 1) X(start_usable, SETUP_VIEW, "SetStartGameEnabled", 1) X(hash64, "NetworkUtility", "GetHashBase64", 1) X(answer, "MenuRpcManager", "SetIsEntitledToLevel", 2)
#define PLAY_CLASSES(X) X(flow, LOBBY_FLOW) X(players_data, "LobbyPlayersDataModel") X(poses, "NodePoseSyncStateManager") X(scores, "ScoreSyncStateManager")
#define X(id, cls, name) static int f_##id;
PLAY_FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
PLAY_METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
PLAY_CLASSES(X)
#undef X

struct key { void *mode; int difficulty; void *level; };  // BeatmapKey

// ---------------------------------------------------------------- how often the room wants to hear where everyone is, and their scores

static struct { int64_t delta, full; } g_rate[2];
static char *part_of(void *object, const char *name) {  // A field of a class that is only known at run time.
    void *field = object ? il2cpp_class_get_field_from_name(BS_FIELD(BsClass *, object, 0), name) : NULL;
    return field ? (char *)object + il2cpp_field_get_offset(field) : NULL;
}
static void use_rates(void) {
    for (int i = 0; i < 2; i++) {
        void *all = g_rate[i].delta ? all_of(i ? k_scores : k_poses) : NULL;
        for (uint64_t k = 0; k < count_of(all); k++) {
            char *state = bs_alive(ONE(all, k)) ? part_of(ONE(all, k), "_localState") : NULL, *buffer = state ? part_of(*(void **)state, "_stateBuffer") : NULL;
            char *delta = buffer ? part_of(*(void **)buffer, "_deltaUpdateFrequency") : NULL, *full = delta ? part_of(*(void **)buffer, "_fullStateUpdateFrequency") : NULL;
            if (full) *(int64_t *)delta = g_rate[i].delta, *(int64_t *)full = g_rate[i].full;
        }
    }
}
static void hear_rates(bool scores, struct in *content) {
    const int64_t delta = get_long(content), full = get_long(content);
    if (content->bad || delta <= 0 || full <= 0 || delta > 60000 || full > 60000) return;
    g_rate[scores].delta = delta, g_rate[scores].full = full, use_rates();
}

// ---------------------------------------------------------------- loading, and waiting for the others

static bool g_told_wait;
static bool others_ready(void *session, const char *level) {
    static void *playing, *away, *wants;
    if (!wants) playing = keep(text("in_gameplay")), away = keep(text("backgrounded")), wants = keep(text(WANTS));
    void *list = BS_FIELD(void *, session, f_all_players), *items = list ? BS_FIELD(void *, list, 0x10) : NULL;
    for (int i = 0; items && i < BS_FIELD(int, list, 0x18) && (uint64_t)i < count_of(items); i++) {
        void *player = ONE(items, i);
        char who[80];
        if (!player || BS_FIELD(BsClass *, player, 0) != k_player || BS_FIELD(bool, player, f_is_me) || BS_FIELD(bool, player, f_is_owner) || !ascii(BS_FIELD(void *, player, f_user_id), who, sizeof(who))) continue;
#define IS(state) BS_CODE(m_has_state, bool, void *, void *)(player, state, m_has_state)
        if (status_of(who, level) != OK && !IS(playing) && !IS(away) && IS(wants)) return false;
#undef IS
    }
    return true;
}
// Each frame in the room. A song that was on its way is here, or will not come: the room wants to know. While the game loads a song, hk_tick() tells it.
static void follow(bool loading) {
    struct orb_map map = { .step = ORB_MAP_FAILED };
    char level[80];
    find_new_songs();
    if (!g_fetch[0] || (g_maps->map(g_fetch, &map) && map.step != ORB_MAP_READY && map.step != ORB_MAP_FAILED)) return;
    snprintf(level, sizeof(level), CUSTOM "%s", g_fetch), g_fetch[0] = 0;
    bs_log("the room's song %s%s", map.step == ORB_MAP_READY ? "is here" : "does not come: ", map.step == ORB_MAP_READY ? "" : map.why);
    if (loading || !g_rpc || strcmp(here(level), g_room.level)) return;
    const int status = answer_for(g_room.level, OK) == OK ? OK : NOT_OWNED;
    note_status("", g_room.level, status);
    if (g_public) sit(status != OK);
    o_answer(g_rpc, outside(text(g_room.level)), status, m_answer);
}
// For a song that the game has to load now and that was not here when the room picked it.
enum arrival { COMING, HERE, GONE };
static enum arrival arrival_of(void *loader, void *setup, struct key *key, char level[80], int64_t late) {
    struct chart chart = { "", key->difficulty };
    char hash[HASH + 1];
    struct orb_map map;
    ascii(BS_FIELD(void *, key->mode, f_mode_name), chart.mode, sizeof(chart.mode));
    const char *own = here(level);
    if (own != level) {  // The game has looked for the files of the other ID.
        snprintf(level, 80, "%s", own);
        BS_SET(setup, f_setup_key + (int)offsetof(struct key, level), text(own));
        void *task = BS_CODE(m_load, void *, void *, void *)(loader, setup, m_load);
        if (task) BS_SET(loader, f_loading, task);
        return task ? HERE : GONE;
    }
    if (!hash_of_id(hash, level) || (g_maps && g_maps->map(hash, &map) && (map.step == ORB_MAP_FAILED || map.step == ORB_MAP_READY))) return GONE;
    if (late > PATIENCE && can_fetch(level, &chart)) {  // The others don't wait any longer. It is here for the next time.
        bs_log("the room's song takes too long"), sit(true);
        return GONE;
    }
    return fetch(level, &chart) ? COMING : GONE;
}
static void (*o_tick)(void *, BsMethod *);
static void hk_tick(void *self, BsMethod *method) {
    enum { NOTHING, LOADING, WAITING };
    static void *no_notes;  // The finished answer "this song could not be loaded".
    CAME(TICK);
    void *setup = BS_FIELD(void *, self, f_setup), *session = BS_FIELD(void *, self, f_loader_session);
    const int before = BS_FIELD(int, self, f_step);
    if (ours()) follow(before == LOADING);
    if (!ours() || !setup || !session || before == NOTHING) { o_tick(self, method); return; }
    struct key *key = &BS_FIELD(struct key, setup, f_setup_key);
    char level[80];
    if (!key->mode || !key->level || !BS_FIELD(int, key->level, 0x10)) return;  // Nothing that could be started.
    const bool named = ascii(key->level, level, sizeof(level));
    if (before == WAITING) {
        if (named && BS_FIELD(int64_t, self, f_start_time) <= BS_CODE(m_sync_time, int64_t, void *)(session, m_sync_time) && !others_ready(session, level)) {
            if (!g_told_wait) bs_log("the song waits for the others"), g_told_wait = true;
            return;
        }
        o_tick(self, method);
        return;
    }
    if (named && other_of(level)) {
        const int64_t late = BS_CODE(m_sync_time, int64_t, void *)(session, m_sync_time) - BS_FIELD(int64_t, self, f_start_time);
        const enum arrival now = arrival_of(self, setup, key, level, late);
        if (now == COMING) {
            void *event = late >= 0 && !BS_FIELD(bool, self, f_said_it) ? BS_FIELD(void *, self, f_still_loads) : NULL;
            if (event) BS_FIELD(bool, self, f_said_it) = true, call_on(event, "Invoke", 0, NULL);  // As the game says it when a song of its own takes long.
            return;
        }
        // Without it, the game must not look for its files.
        struct { bool error; void *notes; } nothing = { true, NULL };
        if (!no_notes) no_notes = keep(done(m_load, &nothing));
        if (now == GONE && no_notes && BS_FIELD(void *, self, f_loading) != no_notes) BS_SET(self, f_loading, no_notes);
    }
    o_tick(self, method);
    if (BS_FIELD(int, self, f_step) != WAITING) return;
    // It gets here even when nothing was loaded. The others wait for this answer.
    struct chart chart = { "", key->difficulty };
    ascii(BS_FIELD(void *, key->mode, f_mode_name), chart.mode, sizeof(chart.mode));
    if (BS_FIELD(void *, self, f_notes) && named && own_level(level) && !can_play(level, &chart)) BS_FIELD(void *, self, f_notes) = NULL;
    const int status = BS_FIELD(void *, self, f_notes) ? OK : NOT_OWNED;
    bs_log("the song is %s", status == OK ? "loaded" : "not here, or not this difficulty");
    g_told_wait = false, use_rates();
    if (named) note_status("", level, status);
    if (g_public) sit(status != OK);  // Who comes in during the countdown may never hear which song was picked.
    if (g_rpc) o_answer(g_rpc, outside(key->level), status, m_answer);
}

// ---------------------------------------------------------------- the start, also without the song

static void *with_chart(void *level, const struct key *key) {  // For a song that is not here, or not with this difficulty.
    char id[80] = "";
    ascii(key->level, id, sizeof(id));
    if (!level) level = stand_in(id[0] ? id : "without a name");
    else if (!other_of(id)) {  // The song itself must not get a chart that it doesn't have.
        static struct picked p;
        static void *instead;
        memset(&p, 0, sizeof(p)), utf8(BS_FIELD(void *, level, f_name), p.name, sizeof(p.name)), utf8(BS_FIELD(void *, level, f_artist), p.artist, sizeof(p.artist));
        p.bpm = BS_FIELD(float, level, f_bpm), p.duration = BS_FIELD(float, level, f_duration);
        if ((instead = new_level(id, &p, "(not in this difficulty)"))) BS_KEEP(instead), level = instead;
    }
    char mode[48] = "";
    if (key->mode) ascii(BS_FIELD(void *, key->mode, f_mode_name), mode, sizeof(mode));
    if (level && key->mode && !has_chart(level, mode, key->difficulty)) add_chart(level, key->mode, key->difficulty);
    return level;
}
static char g_started[80];  // The song that is being played.
static void (*o_play)(void *, void *, struct key *, void *, void *, void *, void *, void *, void *, void *, bool, void *, void *, void *, void *, BsMethod *);
static void hk_play(void *self, void *kind, struct key *key, void *level, void *notes, void *colors, void *modifiers, void *settings, void *practice, void *back, bool test, void *before, void *after,
                    void *finished, void *disconnected, BsMethod *method) {
    CAME(PLAY);
    struct key mine;
    char id[80] = "", mode[48] = "";
    if (ours() && key && ascii(key->level, id, sizeof(id)) && here(id) != id) {  // It came after the room had picked it.
        mine = *key, mine.level = text(here(id)), key = &mine;
        level = songs_model() ? o_level(g_model, mine.level, m_level_of) : level;
    }
    if (ours() && key) {
        const bool known = level != NULL;
        ascii(key->level, id, sizeof(id)), strcpy(g_started, id);
        if (key->mode) ascii(BS_FIELD(void *, key->mode, f_mode_name), mode, sizeof(mode));
        const bool chart = level && has_chart(level, mode, key->difficulty);
        if (!chart) level = with_chart(level, key);
        if (!chart || other_of(id)) notes = NULL;
        if (!notes) sit(true);  // Without notes there is only watching. Until the next song.
        bs_log("start: %s, %s %d. The song is %s, its notes are %s", id[0] ? id : "a song without a name", mode, key->difficulty, !known ? "unknown" : other_of(id) ? "a stand-in" : !chart ? "without this chart" : "here", notes ? "loaded" : "missing");
    }
    o_play(self, kind, key, level, notes, colors, modifiers, settings, practice, back, test, before, after, finished, disconnected, method);
}

// The game compares the results of the others with the number of notes. A custom song has none that everyone agrees on: players may have different difficulties.
static void (*o_finished)(void *, void *, void *, BsMethod *);
static void hk_finished(void *self, void *user, void *results, BsMethod *method) {
    CAME(FINISHED);
    void *data = BS_FIELD(void *, self, f_finished_data), *others = BS_FIELD(void *, self, f_finished_others), *with[2] = { user, results };
    char hash[HASH + 1];
    const bool custom_song = own_level(g_started) || hash_of_id(hash, g_started) || !data || BS_FIELD(int, data, f_note_count) <= 0;
    if (ours() && user && results && others && custom_song && BS_CODE(m_any_results, bool, void *)(results, m_any_results)) call_on(others, "set_Item", 2, with);
    else o_finished(self, user, results, method);
}

// The room said that a song is running, and it ended before this player could get in. The lobby was left out for that song, so it is set up now.
static void (*o_cancelled)(void *, void *, BsMethod *);
static void hk_cancelled(void *self, void *user, BsMethod *method) {
    enum { LOBBY = 1, GAME = 2, SETUP = 1 };
    void *model = BS_FIELD(void *, self, f_lobby_model), *session = BS_FIELD(void *, self, f_lobby_session), *owner = session ? BS_FIELD(void *, session, f_owner) : NULL, *flows = NULL;
    if (ours() && model && owner && !BS_FIELD(bool, self, f_lobby_started) && BS_FIELD(int, self, f_lobby_step) == SETUP && BS_FIELD(int, model, f_room_step) == GAME && same(BS_FIELD(void *, owner, f_user_id), user)) flows = all_of(k_flow);
    for (uint64_t i = 0; i < count_of(flows); i++) {
        void *flow = ONE(flows, i);
        if (!bs_alive(flow) || !BS_FIELD(bool, flow, f_flow_on) || BS_FIELD(void *, flow, f_flow_state) != self) continue;
        void *lobby = BS_FIELD(void *, flow, f_flow_lobby), *fade = BS_FIELD(void *, flow, f_flow_fade);
        if (!bs_alive(lobby) || !bs_alive(fade)) break;
        bs_log("the song ended before the way in: back to the lobby");
        BS_CODE(m_room_step, void, void *, int)(model, LOBBY, m_room_step);
        if (!BS_FIELD(bool, lobby, f_lobby_on)) BS_CODE(m_lobby_on, void, void *)(lobby, m_lobby_on);
        BS_CODE(m_fade_in, void, void *)(fade, m_fade_in);
        break;
    }
    o_cancelled(self, user, method);
}

// ---------------------------------------------------------------- the lobby

// "Use" next to the song of another player. The game would remember its pack, which only a song that is here has.
static void (*o_suggested)(void *, struct key, BsMethod *);
static void hk_suggested(void *self, struct key key, BsMethod *method) {
    char id[80];
    void *players = BS_FIELD(void *, self, f_flow_players);
    if (ours() && players && BS_FIELD(BsClass *, players, 0) == k_players_data && ascii(key.level, id, sizeof(id)) && other_of(id)) BS_CODE(m_publish, void, void *, struct key *)(players, &key, m_publish);
    else o_suggested(self, key, method);
}
// Who doesn't have the song is known a little before the room locks the button.
static void (*o_missing)(void *, void *, BsMethod *);
static void hk_missing(void *self, void *names, BsMethod *method) {
    void *button = BS_FIELD(void *, self, f_start_button);
    if (ours() && names && BS_FIELD(int, names, 0x10) && bs_alive(button) && BS_FIELD(bool, button, f_usable)) BS_CODE(m_start_usable, void, void *, int)(self, 4, m_start_usable);  // 4: somebody doesn't have the song.
    o_missing(self, names, method);
}

// ---------------------------------------------------------------- when there is no way in

static bool (*o_unavailable)(void *, int *, BsMethod *);
static bool hk_unavailable(void *status, int *reason, BsMethod *method) {
    if (status || !ours() || !reason) return o_unavailable(status, reason, method);
    return *reason = 1, true;  // The server gave no answer.
}
static void *(*o_words)(int, BsMethod *);
static void *hk_words(int reason, BsMethod *method) {
    static const char *const version[] = { "Game Version Unknown\nThis server does not support the version of your game.", "Game Version Too Old\nThe room needs a newer version of the game.",
                                           "Game Version Too New\nThe room needs an older version of the game." };
    if (ours() && g_public && reason == 5) return text("The room did not let you in. It probably filled up a moment ago. Please try again.");  // The game would say that there is no such server.
    return ours() && reason >= 50 && reason <= 52 ? text(version[reason - 50]) : o_words(reason, method);
}
static int (*o_reason)(int, BsMethod *);
static int hk_reason(int code, BsMethod *method) { return ours() && code >= 50 ? code : o_reason(code, method); }
// The room tells its owner by this number. It makes it from the player's ID with the name of the service in front.
static void *(*o_hashed)(void *, int, BsMethod *);
static void *hk_hashed(void *id, int platform, BsMethod *method) {
    void *mine = o_hashed(id, platform, method);
    char own[60], long_id[60] = "PSN#", want[80];
    if (!ours() || !g_inside || !ascii(id, long_id + 4, sizeof(long_id) - 4) || strcmp(long_id + 4, own_number())) return mine;
    if (!ascii(BS_CODE(m_hash64, void *, void *)(text(long_id), m_hash64), want, sizeof(want)) || strlen(want) < 22) return mine;
    want[22] = 0;
    if (ascii(mine, own, sizeof(own)) && !strcmp(own, want)) return mine;
    bs_log("the game has another number for this player than the server");
    return text(want);
}

// ---------------------------------------------------------------- more than five players

// The game has places for five players in its intro, its outro and its results. The original plays the intro again for every further group of four. Here the others
// stand in their places at once: the same picture when the song begins.
#define CROWD_FIELDS(X) \
    X(intro_places, INTRO, "_multiplayerPlayersManager") X(intro_bound, INTRO, "_bindingFinished") X(outro_places, "MultiplayerOutroAnimationController", "_multiplayerPlayersManager") \
    X(at_start, PLACES, "_allActiveAtGameStartPlayers") X(entrance, "MultiplayerConnectedPlayerFacade", "_introAnimator") X(entrance_film, "MultiplayerConnectedPlayerIntroAnimator", "_introPlayableDirector") \
    X(rows, RING, "_verticalLinePositions") X(lines, RING, "_horizontalLines") X(ring_size, RING, "_centerResizeController") X(ring_layout, RING, "_layoutProvider") X(ring_center, RING, "_beatmapObjectSpawnCenter") \
    X(edge, "MultiplayerCenterResizeController", "<edgeDistanceFromCenter>k__BackingField") X(spots, "MultiplayerLayoutProvider", "<activePlayerSpotsCount>k__BackingField") X(center, "BeatmapObjectSpawnCenter", "_spawnCenterDistance") \
    X(form_list, "CreateServerFormController", "_maxPlayersList") X(list_value, "FormattedFloatListSettingsController", "_value") X(form_most, "CreateServerFormData", "maxPlayers") \
    X(circle_in, "MultiplayerLobbyController", "_innerCircleRadius") X(circle_out, "MultiplayerLobbyController", "_minOuterCircleRadius") X(stage, "MultiplayerLobbyController", "_multiplayerLobbyCenterStageManager") \
    X(around, "MultiplayerLobbyController", "_menuEnvironmentManager") X(stage_model, "MultiplayerLobbyCenterStageManager", "_lobbyStateDataModel") X(room_rules, "LobbyStateDataModel", "_configuration") \
    X(rule_most, "GameplayServerConfiguration", "maxPlayerCount") X(diff_leads, DIFF_TEXT, "_useAutomaticLeadPlayerSelection") X(diff_player, DIFF_TEXT, "_connectedPlayer")
#define CROWD_METHODS(X) \
    X(place_of, PLACES, "TryGetConnectedPlayerController", 2) X(film_length, "UnityEngine.Playables.PlayableDirector", "get_duration", 0) X(film_time, "UnityEngine.Playables.PlayableDirector", "set_time", 1) \
    X(film_show, "UnityEngine.Playables.PlayableDirector", "Evaluate", 0) X(list_values, "FormattedFloatListSettingsController", "set_values", 1) \
    X(angle, "MultiplayerPlayerPlacement", "GetAngleBetweenPlayersWithEvenAdjustment", 2) X(radius, "MultiplayerPlayerPlacement", "GetOuterCircleRadius", 2) \
    X(transform, "UnityEngine.Component", "get_transform", 0) X(object, "UnityEngine.Component", "get_gameObject", 0) X(object_on, "UnityEngine.GameObject", "SetActive", 1) X(object_seen, "UnityEngine.Behaviour", "get_isActiveAndEnabled", 0) \
    X(find, "UnityEngine.Transform", "Find", 1) X(set_scale, "UnityEngine.Transform", "set_localScale", 1) X(get_place, "UnityEngine.Transform", "get_position", 0) X(set_place, "UnityEngine.Transform", "set_position", 1) \
    X(set_turn, "UnityEngine.Transform", "set_rotation", 1) X(camera, "UnityEngine.Camera", "get_main", 0) X(hand, POSE_LIMIT, "LimitHandPositionRelativeToHead", 2)
#define CROWD_CLASSES(X) X(single, "System.Single") X(room_model, "LobbyStateDataModel")
#define X(id, cls, name) static int f_##id;
CROWD_FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
CROWD_METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
CROWD_CLASSES(X)
#undef X
struct place3 { float x, y, z; };
struct turn4 { float x, y, z, w; };

// The first places of a list, for as long as one function of the game looks at it. Both a List<T> and an array keep their number at the same address.
struct shorter { void *list, *items; int was, moved; };
static void *items_of(void *list) {
    const char *type = list ? il2cpp_class_get_name(BS_FIELD(BsClass *, list, 0)) : "";
    const size_t n = strlen(type);
    if (!strcmp(type, "List`1")) return BS_FIELD(void *, list, 0x10);
    if (n > 2 && !strcmp(type + n - 2, "[]")) return list;
    static bool said;
    if (n && !said) said = true, bs_log("players in a %s: only the game's own way for them", type);
    return NULL;
}
static bool is_me(void *player) { return player && BS_FIELD(BsClass *, player, 0) == k_player && BS_FIELD(bool, player, f_is_me); }
static void swap(void *items, int a, int b) { void *one = ONE(items, a), *two = ONE(items, b); BS_SET_ITEM(items, a, two), BS_SET_ITEM(items, b, one); }
static struct shorter shorten(void *list, int most, bool with_me) {
    struct shorter s = { list, items_of(list), 0, 0 };
    s.was = s.items ? BS_FIELD(int, list, 0x18) : 0;
    if (s.was <= most) return s.list = NULL, s;
    for (int i = most; with_me && i < s.was; i++) if (is_me(ONE(s.items, i))) s.moved = i, swap(s.items, most - 1, i);
    return BS_FIELD(int, list, 0x18) = most, s;
}
static void restore(struct shorter s) {
    if (!s.list) return;
    BS_FIELD(int, s.list, 0x18) = s.was;
    if (s.moved) swap(s.items, 5 - 1, s.moved);
}
static void show_others(void *intro) {  // Everyone who has no part in the intro.
    void *places = BS_FIELD(void *, intro, f_intro_places), *list = places ? BS_FIELD(void *, places, f_at_start) : NULL, *items = items_of(list);
    const int n = items ? BS_FIELD(int, list, 0x18) : 0;
    for (int i = 0, others = 0; n > 5 && i < n; i++) {
        void *player = ONE(items, i), *place = NULL;
        if (!player || BS_FIELD(BsClass *, player, 0) != k_player || is_me(player) || ++others <= 4) continue;
        if (!BS_CODE(m_place_of, bool, void *, void *, void **)(places, BS_FIELD(void *, player, f_user_id), &place, m_place_of) || !bs_alive(place)) continue;
        void *entrance = BS_FIELD(void *, place, f_entrance), *film = bs_alive(entrance) ? BS_FIELD(void *, entrance, f_entrance_film) : NULL;
        if (!bs_alive(film)) continue;
        BS_CODE(m_film_time, void, void *, double)(film, BS_CODE(m_film_length, double, void *)(film, m_film_length), m_film_time), BS_CODE(m_film_show, void, void *)(film, m_film_show);
    }
}
static void (*o_bind_intro)(void *, BsMethod *), (*o_intro)(void *, float, void *, BsMethod *), (*o_skip_intro)(void *, BsMethod *), (*o_bind_outro)(void *, BsMethod *);
static void hk_bind_intro(void *self, BsMethod *method) {
    void *places = ours() && !BS_FIELD(bool, self, f_intro_bound) ? BS_FIELD(void *, self, f_intro_places) : NULL;
    const struct shorter s = shorten(places ? BS_FIELD(void *, places, f_at_start) : NULL, 5, true);
    o_bind_intro(self, method), restore(s);
}
static void hk_intro(void *self, float time, void *then, BsMethod *method) { o_intro(self, time, then, method); if (ours()) show_others(self); }
static void hk_skip_intro(void *self, BsMethod *method) { o_skip_intro(self, method); if (ours()) show_others(self); }
static void hk_bind_outro(void *self, BsMethod *method) {
    void *places = ours() ? BS_FIELD(void *, self, f_outro_places) : NULL, *list = places ? BS_FIELD(void *, places, f_at_start) : NULL;
    const struct shorter s = shorten(items_of(list) && BS_FIELD(int, list, 0x18) > 5 ? list : NULL, 4, false);
    o_bind_outro(self, method), restore(s);
}
static void (*o_rings)(void *, void *, bool, bool, void *, BsMethod *), (*o_pyramid)(void *, void *, void *, void *, BsMethod *);
static void hk_rings(void *self, void *rings, bool mock, bool duel, void *results, BsMethod *method) { const struct shorter s = shorten(ours() ? rings : NULL, 5, false); o_rings(self, rings, mock, duel, results, method), restore(s); }
static void hk_pyramid(void *self, void *results, void *from, void *over, BsMethod *method) { const struct shorter s = shorten(ours() ? results : NULL, 5, false); o_pyramid(self, results, from, over, method), restore(s); }

// Lights for every place around the centre, and the game has them for five. With more, the ones it has are spread over all places.
static void (*o_ring)(void *, BsMethod *);
static void hk_ring(void *self, BsMethod *method) {
    void *rows = BS_FIELD(void *, self, f_rows), *lines = BS_FIELD(void *, self, f_lines), *layout = BS_FIELD(void *, self, f_ring_layout), *size = BS_FIELD(void *, self, f_ring_size), *middle = BS_FIELD(void *, self, f_ring_center);
    const int in_group = (int)count_of(rows), groups = in_group ? (int)count_of(lines) / in_group : 0, spots = layout ? BS_FIELD(int, layout, f_spots) : 0;
    if (!ours() || spots <= 1 || !groups || spots <= groups || !size || !middle) { o_ring(self, method); return; }
    const float edge = BS_FIELD(float, size, f_edge), half = 0.70710678f;
    for (int i = 0; i < groups; i++) {
        const int spot = 1 + (2 * i + 1) * (spots - 1) / (2 * groups);
        const float turn = 6.2831853f / (float)spots * (float)spot, s = sinf(turn / 2), c = cosf(turn / 2);
        for (int row = 0; row < in_group; row++) {
            void *line = ONE(lines, (i + 1) % groups * in_group + row);
            if (!bs_alive(line)) continue;
            BS_CODE(m_object_on, void, void *, bool)(BS_CODE(m_object, void *, void *)(line, m_object), true, m_object_on);
            BS_CODE(m_set_place, void, void *, struct place3)(line, (struct place3){ -edge * sinf(turn), BS_FIELD(float, rows, 0x20 + 4 * row), BS_FIELD(float, middle, f_center) - edge * cosf(turn) }, m_set_place);
            BS_CODE(m_set_turn, void, void *, struct turn4)(line, (struct turn4){ s * half, s * half, c * half, c * half }, m_set_turn);
        }
    }
}

// The server may allow more than five players in a new room.
struct form { uint8_t raw[0x50]; };  // CreateServerFormData
static void (*o_create)(void *, int, bool, BsMethod *);
static struct form (*o_form)(void *, BsMethod *);
static void hk_create(void *self, int players, bool open, BsMethod *method) {
    void *list = BS_FIELD(void *, self, f_form_list), *each = ours() && list ? il2cpp_array_new(k_single, (uintptr_t)(g_server.most - 1)) : NULL;
    if (each) {
        for (int i = 2; i <= g_server.most; i++) BS_FIELD(float, each, 0x20 + 4 * (size_t)(i - 2)) = (float)i;
        BS_CODE(m_list_values, void, void *, void *)(list, each, m_list_values);
        players = players < 2 ? 2 : players > g_server.most ? g_server.most : players;
    }
    o_create(self, players, open, method);
}
static struct form hk_form(void *self, BsMethod *method) {
    struct form form = o_form(self, method);
    void *list = BS_FIELD(void *, self, f_form_list);
    const int players = ours() && list ? (int)BS_FIELD(float, list, f_list_value) : 0;
    if (players >= 2 && players <= g_server.most) BS_FIELD(int, form.raw, f_form_most - 0x10) = players;
    return form;
}
// More players stand in a wider circle, around a larger stage.
static void (*o_lobby)(void *, BsMethod *);
static void hk_lobby(void *self, BsMethod *method) {
    void *stage = BS_FIELD(void *, self, f_stage), *model = stage ? BS_FIELD(void *, stage, f_stage_model) : NULL, *around = BS_FIELD(void *, self, f_around);
    const int most = ours() && model && BS_FIELD(BsClass *, model, 0) == k_room_model ? BS_FIELD(int, model, f_room_rules + f_rule_most - 0x10) : 0;
    static bool wide;  // Of the last room.
    static float inner, outer;
    if (!inner) inner = BS_FIELD(float, self, f_circle_in), outer = BS_FIELD(float, self, f_circle_out);
    BS_FIELD(float, self, f_circle_in) = most > 5 ? 1 : inner, BS_FIELD(float, self, f_circle_out) = most > 5 ? 4.4f : outer;
    o_lobby(self, method);
    if (most <= 5 && !wide) return;
    const float circle = most > 5 ? BS_CODE(m_radius, float, float, float)(BS_CODE(m_angle, float, int, int)(most, 1, m_angle), 1, m_radius) / 4.4f : 1, scale = circle > 1 ? circle : 1;  // 1: in a circle
    if (bs_alive(stage)) BS_CODE(m_set_scale, void, void *, struct place3)(BS_CODE(m_transform, void *, void *)(stage, m_transform), (struct place3){ scale, scale, scale }, m_set_scale);
    static const char *const houses[] = { "MultiplayerLobbyEnvironment/ConstructionL", "MultiplayerLobbyEnvironment/ConstructionR" };
    for (int i = 0; i < 2 && bs_alive(around); i++) {
        void *house = BS_CODE(m_find, void *, void *, void *)(BS_CODE(m_transform, void *, void *)(around, m_transform), text(houses[i]), m_find);
        if (bs_alive(house)) BS_CODE(m_object_on, void, void *, bool)(BS_CODE(m_object, void *, void *)(house, m_object), most <= 18, m_object_on);
    }
    wide = most > 5;
}
// The difference in points over another player's place faces you, wherever you stand.
static void (*o_diff)(void *, int, BsMethod *);
static void hk_diff(void *self, int points, BsMethod *method) {
    o_diff(self, points, method);
    void *player = BS_FIELD(void *, self, f_diff_player);
    if (!ours() || !player || is_me(player) || !BS_FIELD(bool, self, f_diff_leads) || !BS_CODE(m_object_seen, bool, void *)(self, m_object_seen)) return;
    void *camera = ((void *(*)(BsMethod *))*(void *const *)m_camera)(m_camera);
    if (!bs_alive(camera)) return;
    void *panel = BS_CODE(m_transform, void *, void *)(self, m_transform);
    const struct place3 at = BS_CODE(m_get_place, struct place3, void *)(panel, m_get_place), eye = BS_CODE(m_get_place, struct place3, void *)(BS_CODE(m_transform, void *, void *)(camera, m_transform), m_get_place);
    const float x = at.x - eye.x, z = at.z - eye.z;
    if (!(x * x + z * z > 1e-6f && x * x + z * z < 1e9f)) return;
    const float turn = atan2f(x, z) - 1.5707963f;
    BS_CODE(m_set_turn, void, void *, struct turn4)(panel, (struct turn4){ 0, sinf(turn / 2), 0, cosf(turn / 2) }, m_set_turn);
}
// The others may walk wherever they want. The game would hold their heads near the middle of their place.
static void (*o_pose)(void *, struct turn4, struct place3, struct place3, struct place3, struct place3 *, struct place3 *, struct place3 *, BsMethod *);
static void hk_pose(void *self, struct turn4 turn, struct place3 head, struct place3 left, struct place3 right, struct place3 *new_head, struct place3 *new_left, struct place3 *new_right, BsMethod *method) {
    if (!ours() || !g_inside) { o_pose(self, turn, head, left, right, new_head, new_left, new_right, method); return; }
    *new_head = head;
    *new_left = BS_CODE(m_hand, struct place3, void *, struct place3, struct place3)(self, left, head, m_hand), *new_right = BS_CODE(m_hand, struct place3, void *, struct place3, struct place3)(self, right, head, m_hand);
}
