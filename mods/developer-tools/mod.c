// Developer Tools: pictures of what the game draws, a list of its objects, and its own messages, as files that can be read over FTP.
// Only for debugging and for making mods. While it is off, it costs one comparison per frame.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdlib.h>
#include "orbeats_helpers.h"

#define FOLDER ORB_HOME "/logs/pictures"
ORB_SWITCH(on, "Enable debugging (not for normal play)", false)
ORB_CHOICE(when, "Take pictures", 0, "Hold both triggers for 2 s", "Every 10 seconds", "Every minute")
ORB_SWITCH(closer, "Close-ups of the sabers and the nearest note", true)
ORB_CHOICE(objects, "List of objects with every picture", 0, "Off", "Sabers and note", "Everything visible")
ORB_CHOICE(messages, "The game's own messages in the log", 0, "Off", "Errors", "Errors and warnings", "All")

enum { WIDTH = 960, HEIGHT = 540, KEPT = 5, MOST_OBJECTS = 2000, MOST_MESSAGES = 1000 };  // KEPT: rounds, each with up to 4 pictures and a list.
enum { SHOT_VIEW, SHOT_LEFT, SHOT_RIGHT, SHOT_NOTE, LIST, DONE };
static const char *const PART[] = { "view.jpg", "left-saber.jpg", "right-saber.jpg", "note.jpg", "objects.txt" };

#define METHODS(X) \
    X(all, "UnityEngine.Resources", "FindObjectsOfTypeAll", 1) \
    X(clone, "UnityEngine.Object", "Internal_CloneSingle", 1) \
    X(remove, "UnityEngine.Object", "DestroyImmediate", 1) \
    X(name, "UnityEngine.Object", "get_name", 0) \
    X(go_active, "UnityEngine.GameObject", "SetActive", 1) \
    X(go_seen, "UnityEngine.GameObject", "get_activeInHierarchy", 0) \
    X(go_layer, "UnityEngine.GameObject", "get_layer", 0) \
    X(go_parts, "UnityEngine.GameObject", "GetComponents", 1) \
    X(comp_go, "UnityEngine.Component", "get_gameObject", 0) \
    X(comp_tr, "UnityEngine.Component", "get_transform", 0) \
    X(comp_children, "UnityEngine.Component", "GetComponentsInChildren", 2) \
    X(tr_parent, "UnityEngine.Transform", "get_parent", 0) \
    X(tr_pos, "UnityEngine.Transform", "get_position_Injected", 1) \
    X(tr_rot, "UnityEngine.Transform", "get_rotation_Injected", 1) \
    X(tr_scale, "UnityEngine.Transform", "get_lossyScale_Injected", 1) \
    X(tr_place, "UnityEngine.Transform", "SetPositionAndRotation_Injected", 2) \
    X(enable, "UnityEngine.Behaviour", "set_enabled", 1) \
    X(trigger, "VRController", "get_triggerValue", 0) \
    X(cam_fov, "UnityEngine.Camera", "set_fieldOfView", 1) \
    X(cam_near, "UnityEngine.Camera", "set_nearClipPlane", 1) \
    X(cam_eye, "UnityEngine.Camera", "set_stereoTargetEye", 1) \
    X(cam_target, "UnityEngine.Camera", "set_targetTexture", 1) \
    X(cam_render, "UnityEngine.Camera", "Render", 0) \
    X(rt_get, "UnityEngine.RenderTexture", "GetTemporary", 4) \
    X(rt_release, "UnityEngine.RenderTexture", "ReleaseTemporary", 1) \
    X(rt_active, "UnityEngine.RenderTexture", "get_active", 0) \
    X(rt_activate, "UnityEngine.RenderTexture", "set_active", 1) \
    X(tex_new, "UnityEngine.Texture2D", ".ctor", 2) \
    X(tex_read, "UnityEngine.Texture2D", "ReadPixels", 3) \
    X(jpg, "UnityEngine.ImageConversion", "EncodeToJPG", 2) \
    X(rend_on, "UnityEngine.Renderer", "get_enabled", 0) \
    X(rend_mats, "UnityEngine.Renderer", "get_sharedMaterials", 0) \
    X(mesh, "UnityEngine.MeshFilter", "get_sharedMesh", 0) \
    X(points, "UnityEngine.Mesh", "get_vertexCount", 0) \
    X(shader, "UnityEngine.Material", "get_shader", 0) \
    X(supported, "UnityEngine.Shader", "get_isSupported", 0) \
    X(queue, "UnityEngine.Material", "get_renderQueue", 0) \
    X(keywords, "UnityEngine.Material", "get_shaderKeywords", 0) \
    X(id_of, "UnityEngine.Shader", "PropertyToID", 1) \
    X(has_vector, "UnityEngine.Material", "HasVectorImpl", 1) \
    X(color, "UnityEngine.Material", "GetColorImpl_Injected", 2) \
    X(textures, "UnityEngine.Material", "GetTexturePropertyNames", 0) \
    X(texture, "UnityEngine.Material", "GetTextureImpl", 1) \
    X(width, "UnityEngine.Texture", "get_width", 0) \
    X(height, "UnityEngine.Texture", "get_height", 0) \
    X(want_messages, "UnityEngine.Application", "SetLogCallbackDefined", 1)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define BS_ARGS(...) __VA_ARGS__
#define CALL(id, ret, types, ...) BS_CODE(m_##id, ret, BS_ARGS types)(__VA_ARGS__, m_##id)
#define CALL0(id, ret) ((ret (*)(BsMethod *))*(void *const *)m_##id)(m_##id)

#define FIELDS(X) \
    X(camera, "SmoothCamera", "_camera") X(main, "SmoothCamera", "_mainCamera") X(left, "SaberManager", "_leftSaber") X(right, "SaberManager", "_rightSaber") \
    X(top, "Saber", "_saberBladeTopTransform") X(bottom, "Saber", "_saberBladeBottomTransform") X(note, "NoteController", "_noteTransform") X(node, "VRController", "_node")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define CLASSES(X) \
    X(smooth, "SmoothCamera") X(sabers, "SaberManager") X(notes, "NoteController") X(controller, "VRController") X(renderer, "UnityEngine.Renderer") X(filter, "UnityEngine.MeshFilter") \
    X(component, "UnityEngine.Component") X(texture2d, "UnityEngine.Texture2D")
#define X(id, cls) static BsClass *k_##id;
CLASSES(X)
#undef X
static const char *(*g_class_name)(BsClass *);

struct rect { float x, y, w, h; };

// ---------------------------------------------------------------- the game's objects

static int count(void *array) { return array ? BS_FIELD(int, array, 0x18) : 0; }
#define ITEM(a, i) BS_FIELD(void *, a, 0x20 + 8 * (i))
static void *type_of(BsClass *k) { return il2cpp_type_get_object(il2cpp_class_get_type(k)); }
static void *all_of(BsClass *k) { return CALL(all, void *, (void *), type_of(k)); }
static void *go_of(void *component) { return CALL(comp_go, void *, (void *), component); }
static void *tr_of(void *component) { return CALL(comp_tr, void *, (void *), component); }
static bool seen(void *component) {
    void *go = bs_alive(component) ? go_of(component) : NULL;
    return bs_alive(go) && CALL(go_seen, bool, (void *), go);
}
static void *first_seen(BsClass *k) {
    void *all = all_of(k);
    for (int i = 0; i < count(all); i++) if (seen(ITEM(all, i))) return ITEM(all, i);
    return NULL;
}
static struct vec3 place_of(void *tr) {
    struct vec3 p = { 0 };
    CALL(tr_pos, void, (void *, struct vec3 *), tr, &p);
    return p;
}

// The camera that the game keeps for the TV, with all of its effects. It is there in the menu and in songs, mostly switched off.
static void *find_smooth(void) {
    void *all = all_of(k_smooth);
    for (int i = 0; i < count(all); i++) {
        void *s = ITEM(all, i);
        if (bs_alive(s) && bs_alive(BS_FIELD(void *, s, f_camera)) && seen(BS_FIELD(void *, s, f_main))) return s;
    }
    return NULL;
}
static void *find_saber(bool right) {
    void *manager = first_seen(k_sabers), *saber = manager ? BS_FIELD(void *, manager, right ? f_right : f_left) : NULL;
    return seen(saber) ? saber : NULL;
}
static void *find_note(struct vec3 from) {  // Its transform.
    void *all = all_of(k_notes), *best = NULL;
    float least = 1e12f;
    for (int i = 0; i < count(all); i++) {
        void *n = ITEM(all, i), *tr = seen(n) ? BS_FIELD(void *, n, f_note) : NULL;
        if (!bs_alive(tr)) continue;
        const struct vec3 p = place_of(tr);
        const float x = p.x - from.x, y = p.y - from.y, z = p.z - from.z, d = x * x + y * y + z * z;
        if (p.z > from.z && d < least) least = d, best = tr;  // Those that have passed are not worth a look.
    }
    return best;
}

// ---------------------------------------------------------------- files

static int g_round = -1;  // The number of the next one. It goes on where the last start of the game ended.

static void path_of(char *out, size_t size, int round, int part) { snprintf(out, size, FOLDER "/%04d-%s", round, PART[part]); }
static void forget(int round) {
    char path[160];
    for (int i = 0; round >= 0 && i < DONE; i++) path_of(path, sizeof(path), round, i), sceKernelUnlink(path);
}
static void next_round(void) {
    if (g_round < 0) {
        static char list[4096];
        bs_folder(ORB_HOME "/logs"), bs_folder(FOLDER);
        const int fd = sceKernelOpen(FOLDER, 0x20000, 0);  // Read a directory.
        int got;
        while (fd >= 0 && (got = sceKernelGetdents(fd, list, sizeof(list))) > 0)
            for (int at = 0; at + 8 < got;) {
                uint16_t size;
                memcpy(&size, list + at + 4, sizeof(size));
                if (size <= 8 || size > got - at) break;
                const char *name = list + at + 8;
                int digits = 0, n = 0;
                while (digits < 6 && digits < size - 8 && name[digits] >= '0' && name[digits] <= '9') n = n * 10 + name[digits++] - '0';
                if (digits >= 4 && digits < size - 8 && name[digits] == '-' && n > g_round) g_round = n;
                at += size;
            }
        if (fd >= 0) sceKernelClose(fd);
    }
    g_round++;
    forget(g_round - KEPT);
}
static void write_file(int part, const void *data, size_t size) {
    char path[160];
    path_of(path, sizeof(path), g_round, part);
    const int fd = bs_create(path);
    size_t done = 0;
    while (fd >= 0 && done < size) {
        const int64_t n = (int64_t)sceKernelWrite(fd, (const char *)data + done, size - done);
        if (n <= 0) break;
        done += (size_t)n;
    }
    if (fd >= 0) sceKernelClose(fd);
    bs_log("%s: %s, %zu bytes", path, fd >= 0 && done == size ? "written" : "CANNOT BE WRITTEN", size);
}

// ---------------------------------------------------------------- pictures

// A copy of the game's camera draws one picture and is gone again, all at once, so nothing is left in the game.
static void shoot(int part, void *smooth, struct vec3 at, struct quat turn, float fov) {
    enum { ARGB32 = 0, NO_EYE = 0, QUALITY = 92 };
    void *source = go_of(smooth);
    void *go = bs_alive(source) ? CALL(clone, void *, (void *), source) : NULL;
    if (!bs_alive(go) || go == source) { bs_log("%s: no copy of the camera", PART[part]); return; }
    CALL(go_active, void, (void *, bool), go, true);
    void *own = NULL, *parts = CALL(go_parts, void *, (void *, void *), go, type_of(k_smooth));
    if (count(parts)) own = ITEM(parts, 0);
    void *camera = bs_alive(own) && own != smooth ? BS_FIELD(void *, own, f_camera) : NULL;
    if (camera == BS_FIELD(void *, smooth, f_camera)) camera = NULL;  // The game's own is left alone.
    void *tr = bs_alive(camera) ? tr_of(camera) : NULL;
    void *picture = bs_alive(tr) ? ((void *(*)(int, int, int, int, BsMethod *))*(void *const *)m_rt_get)(WIDTH, HEIGHT, 24, ARGB32, m_rt_get) : NULL;
    if (bs_alive(picture)) {
        void *before = CALL0(rt_active, void *);
        CALL(cam_target, void, (void *, void *), camera, picture);  // First of all, so that it never draws on the TV.
        CALL(enable, void, (void *, bool), own, false);
        CALL(enable, void, (void *, bool), camera, false);
        CALL(cam_eye, void, (void *, int), camera, NO_EYE);
        CALL(cam_fov, void, (void *, float), camera, fov);
        CALL(cam_near, void, (void *, float), camera, 0.05f);
        CALL(tr_place, void, (void *, const struct vec3 *, const struct quat *), tr, &at, &turn);
        CALL(cam_render, void, (void *), camera);

        void *copy = il2cpp_object_new(k_texture2d);
        if (copy) CALL(tex_new, void, (void *, int, int), copy, WIDTH, HEIGHT);
        if (bs_alive(copy)) {
            CALL(rt_activate, void, (void *), picture);
            CALL(tex_read, void, (void *, struct rect, int, int), copy, (struct rect){ 0, 0, WIDTH, HEIGHT }, 0, 0);
        }
        CALL(rt_activate, void, (void *), before);
        CALL(cam_target, void, (void *, void *), camera, NULL);
        CALL(rt_release, void, (void *), picture);
        void *file = bs_alive(copy) ? CALL(jpg, void *, (void *, int), copy, QUALITY) : NULL;
        if (bs_alive(copy)) CALL(remove, void, (void *), copy);
        if (count(file) > 0) write_file(part, (char *)file + 0x20, (size_t)count(file));
        else bs_log("%s: the picture could not be read", PART[part]);
    } else bs_log("%s: no picture", PART[part]);
    CALL(remove, void, (void *), go);
}

static struct vec3 turned(struct quat q, struct vec3 v) {
    const struct vec3 t = { 2 * (q.y * v.z - q.z * v.y), 2 * (q.z * v.x - q.x * v.z), 2 * (q.x * v.y - q.y * v.x) };
    return (struct vec3){ v.x + q.w * t.x + q.y * t.z - q.z * t.y, v.y + q.w * t.y + q.z * t.x - q.x * t.z, v.z + q.w * t.z + q.x * t.y - q.y * t.x };
}
static struct vec3 plus(struct vec3 a, struct vec3 b) { return (struct vec3){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static struct quat turn_of(void *tr) {
    struct quat q = { 0, 0, 0, 1 };
    CALL(tr_rot, void, (void *, struct quat *), tr, &q);
    return q;
}

static void take(int part) {
    void *smooth = find_smooth();
    if (!smooth) { bs_log("%s: no camera in this scene", PART[part]); return; }
    void *head = tr_of(BS_FIELD(void *, smooth, f_main));
    if (!bs_alive(head)) return;
    const struct vec3 eyes = place_of(head);
    if (part == SHOT_VIEW) { shoot(part, smooth, eyes, turn_of(head), 75); return; }
    if (part == SHOT_NOTE) {  // From the front, as the player sees it.
        void *note = find_note(eyes);
        if (!note) return;
        const struct quat q = turn_of(note);
        shoot(part, smooth, plus(place_of(note), turned(q, (struct vec3){ 0, 0, -1.2f })), q, 40);
        return;
    }
    void *saber = find_saber(part == SHOT_RIGHT);
    if (!saber || !bs_alive(BS_FIELD(void *, saber, f_top)) || !bs_alive(BS_FIELD(void *, saber, f_bottom))) return;
    // From its right side, looking at the middle of the blade, which then lies across the picture.
    const struct vec3 a = place_of(BS_FIELD(void *, saber, f_top)), b = place_of(BS_FIELD(void *, saber, f_bottom));
    void *tr = tr_of(saber);
    if (!bs_alive(tr)) return;
    const struct quat q = turn_of(tr);
    const float h = 0.70710678f;  // A quarter turn to the left, after the turn of the saber.
    const struct quat look = { h * (q.x + q.z), h * (q.y - q.w), h * (q.z - q.x), h * (q.w + q.y) };
    const struct vec3 middle = { (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2 };
    shoot(part, smooth, plus(middle, turned(q, (struct vec3){ 1.3f, 0, 0 })), look, 40);
}

// ---------------------------------------------------------------- the list

static char g_text[256 * 1024];
static size_t g_used;
__attribute__((format(printf, 1, 2))) static void put(const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    const int n = vsnprintf(g_text + g_used, sizeof(g_text) - g_used, format, ap);
    va_end(ap);
    if (n > 0) g_used += (size_t)n < sizeof(g_text) - g_used ? (size_t)n : sizeof(g_text) - g_used - 1;
}
static const char *plain(void *string, char *out, int size) {  // Other letters than ASCII become a question mark.
    int n = 0;
    for (; string && n < size - 1 && n < BS_FIELD(int, string, 0x10); n++) {
        const uint16_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * n);
        out[n] = c >= ' ' && c < 127 ? (char)c : c == '\n' ? ' ' : '?';
    }
    out[n] = 0;
    return out;
}
static const char *name_of(void *obj, char *out, int size) { return bs_alive(obj) ? plain(CALL(name, void *, (void *), obj), out, size) : "none"; }
static const char *kind(void *obj) { return obj ? g_class_name(BS_FIELD(void *, obj, 0)) : "missing"; }

static void put_path(void *tr, int depth) {
    char name[80];
    void *up = CALL(tr_parent, void *, (void *), tr);
    if (bs_alive(up) && depth < 16) put_path(up, depth + 1);
    put("/%s", name_of(tr, name, sizeof(name)));
}
static void put_material(void *material) {
    char a[96], b[96];
    if (!bs_alive(material)) { put("    material: none\n"); return; }
    void *shader = CALL(shader, void *, (void *), material);
    put("    material %s, shader %s%s, queue %d", name_of(material, a, sizeof(a)), name_of(shader, b, sizeof(b)),
        bs_alive(shader) && !CALL(supported, bool, (void *), shader) ? " (NOT SUPPORTED)" : "", CALL(queue, int, (void *), material));
    static const char *const COLORS[] = { "_Color", "_TintColor", "_EmissionColor", "_AddColor" };
    for (int i = 0; i < 4; i++) {
        void *name = il2cpp_string_new(COLORS[i]);
        if (!name) continue;
        const int id = CALL(id_of, int, (void *), name);
        float c[4] = { 0 };
        if (!CALL(has_vector, bool, (void *, int), material, id)) continue;
        CALL(color, void, (void *, int, float *), material, id, c);
        put(", %s %.2f %.2f %.2f %.2f", COLORS[i], (double)c[0], (double)c[1], (double)c[2], (double)c[3]);
    }
    void *names = CALL(textures, void *, (void *), material);
    for (int i = 0; i < count(names) && i < 12; i++) {
        if (!ITEM(names, i)) continue;
        const int id = CALL(id_of, int, (void *), ITEM(names, i));
        void *t = CALL(texture, void *, (void *, int), material, id);
        if (bs_alive(t)) put(", %s %s %dx%d", plain(ITEM(names, i), a, sizeof(a)), name_of(t, b, sizeof(b)), CALL(width, int, (void *), t), CALL(height, int, (void *), t));
    }
    void *words = CALL(keywords, void *, (void *), material);
    for (int i = 0; i < count(words) && i < 12; i++) put("%s%s", i ? " " : ", keywords ", plain(ITEM(words, i), a, sizeof(a)));
    put("\n");
}
static void put_renderer(void *renderer) {
    char name[96];
    void *go = go_of(renderer), *tr = tr_of(renderer);
    if (!bs_alive(go) || !bs_alive(tr)) return;
    void *parts = CALL(go_parts, void *, (void *, void *), go, type_of(k_component));
    void *filter = CALL(go_parts, void *, (void *, void *), go, type_of(k_filter));
    void *mesh = count(filter) && bs_alive(ITEM(filter, 0)) ? CALL(mesh, void *, (void *), ITEM(filter, 0)) : NULL;
    const struct vec3 p = place_of(tr);
    struct vec3 s = { 0 };
    CALL(tr_scale, void, (void *, struct vec3 *), tr, &s);
    put_path(tr, 0);
    put("\n    layer %d, at %.2f %.2f %.2f, size %.3f %.3f %.3f%s%s, parts:", CALL(go_layer, int, (void *), go), (double)p.x, (double)p.y, (double)p.z, (double)s.x, (double)s.y, (double)s.z,
        CALL(go_seen, bool, (void *), go) ? "" : ", HIDDEN", CALL(rend_on, bool, (void *), renderer) ? "" : ", RENDERER OFF");
    for (int i = 0; i < count(parts) && i < 16; i++) put(" %s", kind(ITEM(parts, i)));
    if (bs_alive(mesh)) put("\n    mesh %s, %d points", name_of(mesh, name, sizeof(name)), CALL(points, int, (void *), mesh));
    put("\n");
    void *materials = CALL(rend_mats, void *, (void *), renderer);
    for (int i = 0; i < count(materials) && i < 16; i++) put_material(ITEM(materials, i));
}
static void put_under(const char *title, void *component) {
    put("---- %s\n", title);
    void *all = component ? CALL(comp_children, void *, (void *, void *, bool), component, type_of(k_renderer), true) : NULL;
    if (!component) put("(not there)\n");
    for (int i = 0; i < count(all) && i < MOST_OBJECTS && g_used < sizeof(g_text) - 1; i++) if (bs_alive(ITEM(all, i))) put_renderer(ITEM(all, i));
}
static void write_list(void) {
    g_used = 0;
    if (objects.now == 1) {
        void *smooth = find_smooth();
        put_under("left saber", find_saber(false)), put_under("right saber", find_saber(true));
        void *head = smooth ? tr_of(BS_FIELD(void *, smooth, f_main)) : NULL;
        put_under("nearest note", bs_alive(head) ? find_note(place_of(head)) : NULL);
    } else {
        void *all = all_of(k_renderer);
        int shown = 0;
        for (int i = 0; i < count(all) && shown < MOST_OBJECTS && g_used < sizeof(g_text) - 1; i++)
            if (seen(ITEM(all, i)) && CALL(rend_on, bool, (void *), ITEM(all, i))) shown++, put_renderer(ITEM(all, i));
        put("---- %d objects, %d of them shown\n", count(all), shown);
    }
    static const char end[] = "\n(cut off here)\n";
    if (g_used == sizeof(g_text) - 1) memcpy(g_text + sizeof(g_text) - sizeof(end), end, sizeof(end));
    write_file(LIST, g_text, g_used);
}

// ---------------------------------------------------------------- when

static void *g_hand[2];
static uint32_t g_hand_handle[2];
static bool triggers_held(void) {
    static uint64_t looked;
    const uint64_t now = sceKernelGetProcessTime();
    if (!seen(g_hand[0]) || !seen(g_hand[1])) {
        if (looked && now - looked < 1000000) return false;  // Looking through all objects takes a while.
        looked = now;
        void *all = all_of(k_controller);
        for (int i = 0; i < count(all); i++) {
            void *c = ITEM(all, i);
            if (!seen(c)) continue;
            const unsigned side = BS_FIELD(unsigned, c, f_node) - 4u;  // XRNode: 4 is the left hand, 5 the right one.
            if (side > 1 || seen(g_hand[side])) continue;
            const uint32_t handle = il2cpp_gchandle_new(c, false);
            if (!handle) continue;
            if (g_hand_handle[side]) il2cpp_gchandle_free(g_hand_handle[side]);
            g_hand_handle[side] = handle;
            g_hand[side] = c;
        }
        if (!seen(g_hand[0]) || !seen(g_hand[1])) return false;
    }
    return CALL(trigger, float, (void *), g_hand[0]) > 0.8f && CALL(trigger, float, (void *), g_hand[1]) > 0.8f;
}

static int g_part = DONE;
static uint64_t g_since;  // The triggers are held, or the last timed picture.
static bool g_used_up;    // One round for each time that they are held.
static void frame(void) {
    const uint64_t now = sceKernelGetProcessTime();
    if (g_part < DONE) {  // One a frame.
        const int part = g_part++;
        if (part == LIST) { if (objects.now) write_list(); }
        else if (part == SHOT_VIEW || orb_on(&closer)) take(part);
        return;
    }
    bool now_please;
    if (when.now) {
        now_please = !g_since || now - g_since >= (when.now == 1 ? 10 : 60) * 1000000ull;
        if (now_please) g_since = now;
    } else {
        if (!triggers_held()) { g_since = 0, g_used_up = false; return; }
        if (!g_since) g_since = now;
        now_please = !g_used_up && now - g_since >= 2000000;
        g_used_up |= now_please;
    }
    if (now_please) next_round(), g_part = SHOT_VIEW;
}

static void (*o_message)(void *, void *, int, bool, BsMethod *);
static void (*o_late)(void *, BsMethod *);
static void hk_late(void *self, BsMethod *method) {  // Once a frame, in the menu and in songs.
    o_late(self, method);
    if (!on.now) { g_part = DONE, g_since = 0, g_used_up = false; return; }
    static bool wanted;
    if (messages.now && o_message && !wanted) wanted = true, ((void (*)(bool, BsMethod *))*(void *const *)m_want_messages)(true, m_want_messages);  // The engine keeps them to itself before that.
    frame();
}

// ---------------------------------------------------------------- the game's own messages

static void hk_message(void *text, void *stack, int type, bool main_thread, BsMethod *method) {
    enum { ERROR, ASSERT, WARNING, LOG, EXCEPTION };
    static int written;
    static char last[300];
    const int level = type == LOG ? 3 : type == WARNING ? 2 : 1;
    if (main_thread && on.now && messages.now >= level && written < MOST_MESSAGES) {  // Other threads are left out: this keeps what was last.
        char line[300], from[200];
        plain(text, line, sizeof(line));
        if (strcmp(line, last)) {
            strcpy(last, line);
            bs_log("game %s: %s", level == 3 ? "says" : level == 2 ? "warns" : "ERROR", line);
            if (level == 1 && stack && plain(stack, from, sizeof(from))[0]) bs_log("    from %s", from);
            if (++written == MOST_MESSAGES) bs_log("too many messages, the rest is left out");
        }
    }
    o_message(text, stack, type, main_thread, method);
}

static bool start(void) {
    if (!bs_runtime_ready()) return false;
    bool ok = (g_class_name = (const char *(*)(BsClass *))orb->runtime("il2cpp_class_get_name")) != NULL;
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    METHODS(X)
#undef X
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls) ok &= (k_##id = bs_class(cls)) != NULL;
    CLASSES(X)
#undef X
    if (!ok || !bs_hook("LightWithIdManager", "LateUpdate", 0, (void *)hk_late, (void **)&o_late)) return false;
    if (!bs_hook("UnityEngine.Application", "CallLogCallback", 4, (void *)hk_message, (void **)&o_message)) bs_log("without the game's own messages");
    return true;
}
ORB_MOD("Developer Tools (debug only)", start, &on, &when, &closer, &objects, &messages)
