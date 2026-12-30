// The game's own avatar as the character: the one from its avatar editor, loaded and dressed by the game itself as in multiplayer.
// Everything here is optional. Without it the default is no character, as before.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#define AVATAR "BeatSaber.BeatAvatarSDK."
#define AVATAR_METHODS(X) \
    X(avatar_new, "BeatSaber.BeatAvatarAdapter.BeatAvatarSystem", "InstantiateAvatar", 3) \
    X(avatar_look, AVATAR "BeatAvatarVisualController", "UpdateAvatarVisual", 1) \
    X(avatar_place, AVATAR "BeatAvatarPoseController", "UpdateTransforms", 6)
#define AVATAR_FIELDS(X) \
    X(flow_avatars, "MainFlowCoordinator", "_avatarSystemCollection") \
    X(avatars_first, "BeatSaber.AvatarCore.AvatarSystemCollection", "_fallbackAvatarSystem") \
    X(avatars_model, "BeatSaber.BeatAvatarAdapter.BeatAvatarSystem", "_avatarDataModel") \
    X(avatars_zenject, "BeatSaber.BeatAvatarAdapter.BeatAvatarSystem", "_container") \
    X(avatar_visual, "BeatSaber.BeatAvatarAdapter.BeatAvatar", "_avatarVisualController") \
    X(avatar_pose, "BeatSaber.BeatAvatarAdapter.BeatAvatar", "_avatarPoseController") \
    X(avatar_head, AVATAR "BeatAvatarPoseController", "_headTransform") \
    X(visual_parts, AVATAR "BeatAvatarVisualController", "_avatarPartsModel") \
    X(model_parts, AVATAR "AvatarDataModel", "_avatarPartsModel") \
    X(model_data, AVATAR "AvatarDataModel", "_avatarData")
#define AVATAR_CLASSES(X) \
    X(main_flow, "MainFlowCoordinator") X(avatar, "BeatSaber.BeatAvatarAdapter.BeatAvatar") X(avatar_system, "BeatSaber.BeatAvatarAdapter.BeatAvatarSystem") \
    X(avatar_data, AVATAR "AvatarData")
#define X(id, cls, name, argc) static BsMethod *m_##id;
AVATAR_METHODS(X)
#undef X
#define X(id, cls, name) static int f_##id;
AVATAR_FIELDS(X)
#undef X
#define X(id, cls) static BsClass *k_##id;
AVATAR_CLASSES(X)
#undef X
static void *(*il2cpp_runtime_invoke)(BsMethod *, void *, void **, void **);
static void *(*il2cpp_class_get_field_from_name)(BsClass *, const char *);
static size_t (*il2cpp_field_get_offset)(void *);

enum { DATA_ROOM = 512, TRIES = 3 };
static bool g_avatar_works;
static double g_avatar_asked;         // When. The game takes less than a second.
static struct held g_avatar_lost[3];   // Loads that took too long. What still comes of them is thrown away.
static struct held g_avatar_task, g_avatar_visual, g_avatar_pose, g_avatar_model;
static char g_avatar_worn[DATA_ROOM];  // The clothes and colours that it shows.
static size_t g_avatar_data;           // Their size, 0 when nothing is shown yet.

static void avatar_ready(void) {
    bool ok = true;
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    AVATAR_METHODS(X)
#undef X
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    AVATAR_FIELDS(X)
#undef X
#define X(id, cls) ok &= (k_##id = bs_class(cls)) != NULL;
    AVATAR_CLASSES(X)
#undef X
    ok &= (il2cpp_runtime_invoke = (void *(*)(BsMethod *, void *, void **, void **))orb->runtime("il2cpp_runtime_invoke")) != NULL;
    ok &= (il2cpp_class_get_field_from_name = (void *(*)(BsClass *, const char *))orb->runtime("il2cpp_class_get_field_from_name")) != NULL;
    ok &= (il2cpp_field_get_offset = (size_t (*)(void *))orb->runtime("il2cpp_field_get_offset")) != NULL;
    g_avatar_works = ok;
    if (!ok) bs_log("the game's own avatar can't be used");
}

static void avatar_forget(void) {  // A load that is still going on is not forgotten, or its avatar would stay in the scene. It needs the model, too.
    hold(&g_avatar_visual, NULL), hold(&g_avatar_pose, NULL);
    g_avatar_data = 0;
}

static bool avatar_wrong(const char *what) {
    bs_log("no avatar: %s", what);
    g_body_failed = true;
    return false;
}

// Asks the game for the avatar. It comes some frames later.
static void avatar_ask(void) {
    if (!g_avatar_works) { g_body_failed = true; return; }
    if (g_avatar_tries++ == TRIES) { avatar_wrong("it did not stay"); return; }
    void *flows = CALL(all_of_type, void *, (void *), type_of(k_main_flow)), *flow = NULL;
    for (int i = 0; i < array_len(flows); i++) if (bs_alive(ITEMS(void *, flows)[i]) && BS_FIELD(void *, ITEMS(void *, flows)[i], f_flow_avatars)) flow = ITEMS(void *, flows)[i];
    void *system = flow ? BS_FIELD(void *, BS_FIELD(void *, flow, f_flow_avatars), f_avatars_first) : NULL;
    if (!system || BS_FIELD(BsClass *, system, 0) != k_avatar_system) { avatar_wrong("the game has another kind"); return; }
    void *model = BS_FIELD(void *, system, f_avatars_model);
    if (!model) { avatar_wrong("no clothes"); return; }
    int32_t lobby = 2, detail = 0;  // AvatarDisplayContext.MultiplayerLobby, and the best look.
    void *with[] = { &lobby, &detail, BS_FIELD(void *, system, f_avatars_zenject) }, *thrown = NULL;
    void *task = il2cpp_runtime_invoke(m_avatar_new, system, with, &thrown);
    if (!task || thrown) { avatar_wrong("the game refused"); return; }
    hold(&g_avatar_task, task);
    hold(&g_avatar_model, model);
    g_avatar_asked = (double)sceKernelGetProcessTime() / 1e6;
    bs_log("asked the game for the avatar");
}

static int task_field(void *task, const char *name) {
    void *f = il2cpp_class_get_field_from_name(BS_FIELD(BsClass *, task, 0), name);
    return f ? (int)il2cpp_field_get_offset(f) : -1;
}

static void avatar_late(void) {
    for (int i = 0; i < 3; i++) {
        void *task = g_avatar_lost[i].obj;
        if (!task) continue;
        const int flags = task_field(task, "m_stateFlags"), result = task_field(task, "m_result"), state = flags < 0 || result < 0 ? 0x200000 : BS_FIELD(int, task, flags);
        if (!(state & (0x200000 | 0x400000 | 0x1000000))) continue;
        void *avatar = state & 0x1000000 ? BS_FIELD(void *, task, result) : NULL;
        if (bs_alive(avatar)) CALL(obj_destroy, void, (void *), CALL(comp_go, void *, (void *), avatar));
        hold(&g_avatar_lost[i], NULL);
    }
}

// When the game has finished loading, the avatar becomes the character, or goes away when it isn't wanted any more.
static void avatar_arrives(bool wanted) {
    avatar_late();
    enum { FAILED = 0x200000 | 0x400000, DONE = 0x1000000 };  // Task.TASK_STATE_FAULTED, _CANCELED and _RAN_TO_COMPLETION
    void *task = g_avatar_task.obj;
    if (!task) return;
    const int flags = task_field(task, "m_stateFlags"), result = task_field(task, "m_result");
    const int state = flags < 0 || result < 0 ? FAILED : BS_FIELD(int, task, flags);
    if (!(state & (FAILED | DONE))) {
        if ((double)sceKernelGetProcessTime() / 1e6 - g_avatar_asked < 10) return;
        bs_log("the avatar takes too long, asking again");
        for (int i = 0; i < 3; i++) if (!g_avatar_lost[i].obj) { hold(&g_avatar_lost[i], task); break; }
        hold(&g_avatar_task, NULL);  // avatar_draw() asks again, at most TRIES times in a scene.
        return;
    }
    void *avatar = state & DONE ? BS_FIELD(void *, task, result) : NULL;
    hold(&g_avatar_task, NULL);
    if (!(state & DONE)) { if (wanted) avatar_wrong("the game could not load it"); return; }
    if (!bs_alive(avatar)) return;  // The scene it was made in is gone. The next frame asks again.
    void *visual = BS_FIELD(BsClass *, avatar, 0) == k_avatar ? BS_FIELD(void *, avatar, f_avatar_visual) : NULL, *pose = visual ? BS_FIELD(void *, avatar, f_avatar_pose) : NULL;
    const bool good = bs_alive(visual) && bs_alive(pose) && bs_alive(BS_FIELD(void *, pose, f_avatar_head));
    if (!wanted || !good || bs_alive(g_body.obj)) {
        CALL(obj_destroy, void, (void *), CALL(comp_go, void *, (void *), avatar));
        if (wanted && !good) avatar_wrong("it has other parts");
        return;
    }
    hold(&g_body, CALL(go_tr, void *, (void *), new_object("CustomCharacter", NULL, LAYER_OUTSIDE)));
    void *tr = CALL(comp_tr, void *, (void *), avatar);
    CALL(tr_parent, void, (void *, void *, bool), tr, g_body.obj, false);
    CALL(tr_place_in, void, (void *, const float *, const float *), tr, (const float[]){ 0, 0, 0 }, (const float[]){ 0, 0, 0, 1 });
    void *all = component_children(avatar, k_transform);
    for (int i = 0; i < array_len(all); i++) CALL(go_layer, void, (void *, int), CALL(comp_go, void *, (void *), ITEMS(void *, all)[i]), character_seen() ? LAYER_AVATAR : LAYER_OUTSIDE);
    all = component_children(BS_FIELD(void *, pose, f_avatar_head), k_transform);  // The face would be in front of the player's own eyes.
    for (int i = 0; i < array_len(all); i++) CALL(go_layer, void, (void *, int), CALL(comp_go, void *, (void *), ITEMS(void *, all)[i]), LAYER_OUTSIDE);
    void *parts = BS_FIELD(void *, g_avatar_model.obj, f_model_parts);
    if (!BS_FIELD(void *, visual, f_visual_parts) && parts) BS_SET(visual, f_visual_parts, parts);
    hold(&g_avatar_visual, visual), hold(&g_avatar_pose, pose);
    g_avatar_data = 0;
    bs_log("character is the game's avatar");
}

// Clothes and colours as they are in the game's editor, at once when they change there.
static void avatar_dress(void) {
    void *data = BS_FIELD(void *, g_avatar_model.obj, f_model_data);
    size_t size = data ? (size_t)il2cpp_class_instance_size(k_avatar_data) : 0;
    if (size <= 0x10) return;  // Not loaded yet.
    size = (size < DATA_ROOM ? size : DATA_ROOM) - 0x10;
    if (g_avatar_data == size && !memcmp(g_avatar_worn, (char *)data + 0x10, size)) return;
    memcpy(g_avatar_worn, (char *)data + 0x10, size);
    g_avatar_data = size;
    void *with[] = { data }, *thrown = NULL;
    il2cpp_runtime_invoke(m_avatar_look, g_avatar_visual.obj, with, &thrown);
    if (thrown) bs_log("the avatar can't wear what is chosen");
}

// `in` is the head and both hands. False when there is nothing to see yet.
static bool avatar_draw(const struct bsm_pose in[3]) {
    if (!shown(g_body.obj)) {  // It goes away with the scene it was made in.
        if (g_avatar_task.obj) return false;
        character_remove();
        avatar_ask();
        return false;
    }
    if (!bs_alive(g_avatar_pose.obj) || !bs_alive(g_avatar_visual.obj)) return false;
    avatar_dress();
    struct quat4 turn[3];
    for (int i = 0; i < 3; i++) turn[i] = q_unit((struct quat4){ in[i].q[0], in[i].q[1], in[i].q[2], in[i].q[3] });
    CALL(avatar_place, void, (void *, struct v3, struct v3, struct v3, struct quat4, struct quat4, struct quat4), g_avatar_pose.obj,
         v3_of(in[0].p), v3_of(in[1].p), v3_of(in[2].p), turn[0], turn[1], turn[2]);
    return true;
}
