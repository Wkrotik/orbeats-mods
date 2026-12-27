// The Developer Tools in a small stand-in for the game: when pictures are taken, what is written, what stays, and that nothing happens while they are off.
#define MOD_ID "developer-tools"
#define MOD_VERSION "test"
#include <assert.h>
#include <math.h>
#include "../mods/developer-tools/mod.c"

static char journal[1 << 20];
static void log_(const char *id, const char *line) { (void)id; if (strlen(journal) + strlen(line) + 2 < sizeof(journal)) strcat(strcat(journal, line), "\n"); }

// ---- Objects. Each one is its own GameObject and Transform.
struct type { const char *name; };
static struct type T_SMOOTH = { "SmoothCamera" }, T_SABERS = { "SaberManager" }, T_NOTE = { "NoteController" }, T_HAND = { "VRController" }, T_MESH = { "MeshRenderer" }, T_OTHER = { "Other" };
struct object {
    struct type *type; void *lock; void *alive;
    void *link[4];
    int number;
    float trigger;
    bool active, enabled, drawn;
    const char *name;
    struct object *up;
    struct { struct vec3 p; struct quat q; } at;
};
#define OBJECT(t, n, ...) { .type = &t, .alive = &T_OTHER, .active = true, .enabled = true, .name = n, .at = { .q = { 0, 0, 0, 1 } }, __VA_ARGS__ }
static struct object head = OBJECT(T_OTHER, "MainCamera"), camera = OBJECT(T_OTHER, "Camera"), smooth = OBJECT(T_SMOOTH, "Smooth", .link = { &camera, &head }),
    top[2] = { OBJECT(T_OTHER, "Top"), OBJECT(T_OTHER, "Top") }, bottom[2] = { OBJECT(T_OTHER, "Bottom"), OBJECT(T_OTHER, "Bottom") },
    saber[2] = { OBJECT(T_OTHER, "LeftSaber", .link = { &top[0], &bottom[0] }), OBJECT(T_OTHER, "RightSaber", .link = { &top[1], &bottom[1] }) },
    sabers = OBJECT(T_SABERS, "Sabers", .link = { &saber[0], &saber[1] }), hand[2] = { OBJECT(T_HAND, "L", .number = 4), OBJECT(T_HAND, "R", .number = 5) },
    note[3] = { OBJECT(T_NOTE, "Far", .link = { &note[0] }), OBJECT(T_NOTE, "Near", .link = { &note[1] }), OBJECT(T_NOTE, "Passed", .link = { &note[2] }) },
    mesh = OBJECT(T_MESH, "Blade \u263A", .up = &saber[0]), copy_smooth, copy_camera, target = OBJECT(T_OTHER, "Target"), texture = OBJECT(T_OTHER, "Dots"),
    material = OBJECT(T_OTHER, "Glow"), shader = OBJECT(T_OTHER, "Custom/Glow");

struct array { void *cls, *lock, *bounds; int64_t n; void *item[2100]; };
_Static_assert(offsetof(struct array, n) == 0x18 && offsetof(struct array, item) == 0x20, "as in the game");
struct text { void *cls, *lock; int n; uint16_t c[400]; };
static struct array *list(int n, ...) {
    static struct array ring[16];
    static int next;
    struct array *a = &ring[next++ % 16];
    va_list ap;
    va_start(ap, n);
    for (int i = 0; i < n; i++) a->item[i] = va_arg(ap, void *);
    va_end(ap);
    a->n = n;
    return a;
}
static void *text(const char *s) {
    static struct text ring[32];
    static int next;
    struct text *t = &ring[next++ % 32];
    for (t->n = 0; s[t->n] && t->n < 400; t->n++) t->c[t->n] = (unsigned char)s[t->n];
    return t;
}

static int searches, copies, removed, renders, many;
static bool no_camera, no_copy, no_picture, no_texture, no_file, own_camera;
static void *active_target;
static struct { struct vec3 p; struct quat q; float fov; } shot[8];
#define M BsMethod *m
#define F(name, ret, ...) static ret name(__VA_ARGS__) { (void)m;
F(s_all, void *, void *t, M) searches++;
    if (t == &T_SMOOTH) return no_camera ? list(0) : list(1, &smooth);
    if (t == &T_SABERS) return list(1, &sabers);
    if (t == &T_NOTE) return list(3, &note[0], &note[1], &note[2]);
    if (t == &T_HAND) return list(2, &hand[0], &hand[1]);
    static struct array all;  // Not one of the ring: the mod looks at others while it goes through this one.
    all.n = many ? many : 1;
    for (int i = 0; i < all.n; i++) all.item[i] = &mesh;
    return &all;
}
#define OBJ(name, ret, ...) F(name, ret, void *self, __VA_ARGS__) struct object *o = self;
OBJ(s_clone, void *, M) assert(o == &smooth); copies++;
    copy_smooth = smooth, copy_camera = camera, copy_smooth.link[0] = own_camera ? &camera : &copy_camera;
    return no_copy ? NULL : &copy_smooth;
}
OBJ(s_remove, void, M) assert(o->alive && o != &camera && o != &smooth); o->alive = NULL, removed++; }
OBJ(s_name, void *, M) assert(o->alive); return text(o->name); }
OBJ(s_set_active, void, bool is, M) o->active = is; }
OBJ(s_seen, bool, M) return o->active; }
OBJ(s_layer, int, M) (void)o; return 12; }
OBJ(s_parts, void *, void *t, M) return t == &T_SMOOTH ? list(o == &copy_smooth, o) : t == k_filter ? list(o == &mesh, o) : list(3, o, NULL, o); }
OBJ(s_self, void *, M) assert(o->alive); return o; }
OBJ(s_children, void *, void *t, bool hidden, M) (void)t; assert(hidden); return o == &saber[0] ? list(1, &mesh) : list(0); }
OBJ(s_parent, void *, M) return o->up; }
OBJ(s_pos, void, struct vec3 *p, M) assert(o->alive); *p = o->at.p; }
OBJ(s_rot, void, struct quat *q, M) *q = o->at.q; }
OBJ(s_scale, void, struct vec3 *p, M) (void)o; *p = (struct vec3){ 1, 1, 1 }; }
OBJ(s_place, void, const struct vec3 *p, const struct quat *q, M) assert(o == &copy_camera); o->at.p = *p, o->at.q = *q; }
OBJ(s_enable, void, bool is, M) assert(o == &copy_smooth || o == &copy_camera); o->enabled = is; }
OBJ(s_trigger, float, M) return o->trigger; }
OBJ(s_fov, void, float v, M) assert(o == &copy_camera); o->trigger = v; }
OBJ(s_float, void, float v, M) (void)v; assert(o == &copy_camera); }
OBJ(s_int, void, int v, M) assert(o == &copy_camera && !v); }
OBJ(s_target, void, void *t, M) assert(o == &copy_camera); o->link[0] = t; }
OBJ(s_render, void, M) assert(o == &copy_camera && o->link[0] == &target && !o->enabled && !copy_smooth.enabled && copy_smooth.active);
    active_target = &target;  // The mod must restore what was active before Render.
    shot[renders % 8].p = o->at.p, shot[renders % 8].q = o->at.q, shot[renders % 8].fov = o->trigger, renders++;
}
static int temporary;
F(s_temporary, void *, int w, int h, int d, int f, M) assert(w == 960 && h == 540 && d == 24 && !f); if (no_picture) return NULL; temporary++; return &target; }
F(s_release, void, void *t, M) assert(t == &target && active_target != t && !copy_camera.link[0]); temporary--; }
static void *s_active(M) { (void)m; return active_target; }
F(s_activate, void, void *t, M) active_target = t; }
OBJ(s_tex_new, void, int w, int h, M) assert(w == 960 && h == 540); *o = (struct object)OBJECT(T_OTHER, "Copy"); }
OBJ(s_read, void, struct rect r, int x, int y, M) assert(o->alive && active_target == &target && r.w == 960 && r.h == 540 && !r.x && !r.y && !x && !y); }
F(s_jpg, void *, void *t, int quality, M) (void)t; assert(quality > 50); struct array *a = list(0); memcpy(a->item, "JPG", 3); return no_file ? NULL : (a->n = 12000, a); }
F(s_yes, bool, void *o, M) (void)o; return true; }
F(s_materials, void *, void *o, M) (void)o; return list(2, &material, NULL); }
F(s_number, int, void *o, M) (void)o; return 3000; }
F(s_shader, void *, void *o, M) (void)o; return &shader; }
F(s_no, bool, void *o, M) (void)o; return false; }
F(s_words, void *, void *o, M) (void)o; return list(1, text("GLOW_ON")); }
F(s_id, int, void *s, M) struct text *t = s; return t->c[1] == 'C' ? 1 : t->c[1] == 'M' ? 2 : 3; }
F(s_has, bool, void *o, int id, M) (void)o; return id == 1; }
F(s_color, void, void *o, int id, float *c, M) (void)o; assert(id == 1); c[0] = 1, c[1] = 0.5f, c[2] = 0, c[3] = 0.25f; }
F(s_textures, void *, void *o, M) (void)o; return list(2, text("_MainTex"), text("_Bump")); }
F(s_texture, void *, void *o, int id, M) (void)o; return id == 2 ? &texture : NULL; }
static int wants;
F(s_want, void, bool is, M) assert(is); wants++; }
static int messages_seen, lates;
F(s_message, void, void *a, void *b, int c, bool d, M) (void)a, (void)b, (void)c, (void)d; messages_seen++; }
F(s_late, void, void *self, M) (void)self; lates++; }

static const struct { const char *cls, *name; void *code; } CODE[] = {
    { "UnityEngine.Resources", "FindObjectsOfTypeAll", s_all }, { "UnityEngine.Object", "Internal_CloneSingle", s_clone }, { "UnityEngine.Object", "DestroyImmediate", s_remove },
    { "UnityEngine.Object", "get_name", s_name }, { "UnityEngine.GameObject", "SetActive", s_set_active }, { "UnityEngine.GameObject", "get_activeInHierarchy", s_seen },
    { "UnityEngine.GameObject", "get_layer", s_layer }, { "UnityEngine.GameObject", "GetComponents", s_parts }, { "UnityEngine.Component", "get_gameObject", s_self },
    { "UnityEngine.Component", "get_transform", s_self }, { "UnityEngine.Component", "GetComponentsInChildren", s_children }, { "UnityEngine.Transform", "get_parent", s_parent },
    { "UnityEngine.Transform", "get_position_Injected", s_pos }, { "UnityEngine.Transform", "get_rotation_Injected", s_rot }, { "UnityEngine.Transform", "get_lossyScale_Injected", s_scale },
    { "UnityEngine.Transform", "SetPositionAndRotation_Injected", s_place }, { "UnityEngine.Behaviour", "set_enabled", s_enable }, { "VRController", "get_triggerValue", s_trigger },
    { "UnityEngine.Camera", "set_fieldOfView", s_fov }, { "UnityEngine.Camera", "set_nearClipPlane", s_float }, { "UnityEngine.Camera", "set_stereoTargetEye", s_int },
    { "UnityEngine.Camera", "set_targetTexture", s_target }, { "UnityEngine.Camera", "Render", s_render }, { "UnityEngine.RenderTexture", "GetTemporary", s_temporary },
    { "UnityEngine.RenderTexture", "ReleaseTemporary", s_release }, { "UnityEngine.RenderTexture", "get_active", s_active }, { "UnityEngine.RenderTexture", "set_active", s_activate },
    { "UnityEngine.Texture2D", ".ctor", s_tex_new }, { "UnityEngine.Texture2D", "ReadPixels", s_read }, { "UnityEngine.ImageConversion", "EncodeToJPG", s_jpg },
    { "UnityEngine.Renderer", "get_enabled", s_yes }, { "UnityEngine.Renderer", "get_sharedMaterials", s_materials }, { "UnityEngine.MeshFilter", "get_sharedMesh", s_self },
    { "UnityEngine.Mesh", "get_vertexCount", s_number }, { "UnityEngine.Material", "get_shader", s_shader }, { "UnityEngine.Shader", "get_isSupported", s_no },
    { "UnityEngine.Material", "get_renderQueue", s_number }, { "UnityEngine.Material", "get_shaderKeywords", s_words }, { "UnityEngine.Shader", "PropertyToID", s_id },
    { "UnityEngine.Material", "HasVectorImpl", s_has }, { "UnityEngine.Material", "GetColorImpl_Injected", s_color }, { "UnityEngine.Material", "GetTexturePropertyNames", s_textures },
    { "UnityEngine.Material", "GetTextureImpl", s_texture }, { "UnityEngine.Texture", "get_width", s_number }, { "UnityEngine.Texture", "get_height", s_number },
    { "UnityEngine.Application", "SetLogCallbackDefined", s_want } };
enum { CODES = sizeof(CODE) / sizeof(*CODE) };
static int asked, without = -1;
static bool no_messages;
static const void *find_method(const char *cls, const char *name, unsigned n) {
    (void)n;
    for (int i = 0; i < CODES; i++) if (!strcmp(CODE[i].cls, cls) && !strcmp(CODE[i].name, name)) return asked++ == without ? NULL : &CODE[i].code;
    fprintf(stderr, "%s.%s\n", cls, name);
    abort();
}
static int find_field(const char *cls, const char *name) {
    (void)cls;
    return !strcmp(name, "_node") ? offsetof(struct object, number) : (int)offsetof(struct object, link) + 8 * (!strcmp(name, "_mainCamera") || !strcmp(name, "_rightSaber") || !strcmp(name, "_saberBladeBottomTransform"));
}
static void *find_class(const char *name) {
    static struct type other[8];
    static int n;
    return !strcmp(name, "SmoothCamera") ? &T_SMOOTH : !strcmp(name, "SaberManager") ? &T_SABERS : !strcmp(name, "NoteController") ? &T_NOTE : !strcmp(name, "VRController") ? &T_HAND : &other[n++ % 8];
}
static bool hook(const char *cls, const char *name, unsigned n, void *to, void **original) {
    (void)cls, (void)n, (void)to;
    if (!strcmp(name, "CallLogCallback")) return no_messages ? false : (*original = (void *)s_message, true);
    return *original = (void *)s_late, true;
}
static void *id(void *x) { return x; }
static const char *class_name(void *c) { return ((struct type *)c)->name; }
static void *object_new(void *c) { static struct object ring[4]; static int n; (void)c; return no_texture ? NULL : &ring[n++ % 4]; }
static void *string_new(const char *s) { return text(s); }
static uint32_t pin(void *o, bool b) { (void)o, (void)b; return 1; }
static void unpin(uint32_t h) { assert(h == 1); }
static void *runtime(const char *name) {
    return !strcmp(name, "il2cpp_class_get_name") ? (void *)class_name : !strcmp(name, "il2cpp_object_new") ? (void *)object_new : !strcmp(name, "il2cpp_string_new") ? (void *)string_new
        : !strcmp(name, "il2cpp_gchandle_new") ? (void *)pin : !strcmp(name, "il2cpp_gchandle_free") ? (void *)unpin : (void *)id;
}

static void frames(int n, float left, float right) { hand[0].trigger = left, hand[1].trigger = right; for (int i = 0; i < n; i++) clock_now += 16667, hk_late(&head, NULL); }
static int files(void) {
    DIR *d = opendir(on_disk(FOLDER));
    int n = 0;
    for (struct dirent *e; d && (e = readdir(d));) n += e->d_name[0] != '.';
    if (d) closedir(d);
    return n;
}
static bool has(const char *name) { char p[200]; snprintf(p, sizeof(p), FOLDER "/%s", name); return access(on_disk(p), F_OK) == 0; }
static bool near3(struct vec3 a, float x, float y, float z) { return fabsf(a.x - x) < 1e-4f && fabsf(a.y - y) < 1e-4f && fabsf(a.z - z) < 1e-4f; }
static struct vec3 forward(struct quat q) { return turned(q, (struct vec3){ 0, 0, 1 }); }

int main(void) {
    static const struct orb_api api = { sizeof(api), log_, find_class, find_field, find_method, hook, runtime };
    orb = &api;
    assert(mkdtemp(disk) && !mkdir(on_disk("/data"), 0700) && !mkdir(on_disk(ORB_HOME), 0700));
    assert(start()), without = 0;
    for (int n = asked; without < n; without++) asked = 0, assert(!start());  // Each missing method keeps the mod off.
    without = -1, no_messages = true, asked = 0;
    o_message = NULL;
    assert(start() && strstr(journal, "without the game's own messages"));
    on.now = messages.now = 1, hk_late(&head, NULL);
    assert(!wants);
    on.now = messages.now = lates = searches = 0;
    no_messages = false, assert(start());

    head.at.p = (struct vec3){ 0, 1.7f, 0 };
    note[0].at.p = (struct vec3){ 0, 1, 20 }, note[1].at.p = (struct vec3){ 0.5f, 1, 5 }, note[2].at.p = (struct vec3){ 0, 1, -1 };
    for (int i = 0; i < 2; i++) bottom[i].at.p = (struct vec3){ (float)i, 1, 0 }, top[i].at.p = (struct vec3){ (float)i, 1, 1 };

    // Off: nothing is even looked for.
    clock_now = 1000000;
    frames(500, 1, 1);
    assert(!searches && !copies && lates == 500 && !files() && !wants);

    // Both triggers for two seconds: one round, until they are let go.
    on.now = 1;
    frames(300, 1, 0), frames(100, 1, 1), frames(1, 0, 0), frames(100, 1, 1);
    assert(!copies);
    frames(400, 1, 1);
    assert(copies == 4 && renders == 4 && files() == 4 && has("0000-view.jpg") && has("0000-left-saber.jpg") && has("0000-right-saber.jpg") && has("0000-note.jpg"));
    assert(removed == 8 && !temporary && !active_target && camera.enabled && smooth.enabled);
    assert(near3(shot[0].p, 0, 1.7f, 0) && shot[0].fov == 75);
    assert(near3(shot[1].p, 1.3f, 1, 0.5f) && near3(forward(shot[1].q), -1, 0, 0) && near3(shot[2].p, 2.3f, 1, 0.5f));
    assert(near3(shot[3].p, 0.5f, 1, 3.8f) && near3(forward(shot[3].q), 0, 0, 1));  // The nearest one that has not passed.
    char p[200];
    struct stat st;
    snprintf(p, sizeof(p), "%s", on_disk(FOLDER "/0000-view.jpg"));
    assert(!stat(p, &st) && st.st_size == 12000 && (st.st_mode & 0777) == 0666);

    // A turned saber: still from its side.
    const float r = sqrtf(0.5f);
    saber[0].at.q = (struct quat){ -r, 0, 0, r };  // Points up.
    frames(1, 0, 0), frames(150, 1, 1);
    assert(renders == 8 && near3(forward(shot[5].q), -1, 0, 0) && has("0001-view.jpg"));

    // By the clock, with lists. The newest five rounds stay.
    frames(1, 0, 0), when.now = 1, objects.now = 1, renders = 0;
    frames(60 * 95, 0, 0);
    assert(renders == 40 && files() == 25 && has("0011-objects.txt") && !has("0006-view.jpg"));
    snprintf(p, sizeof(p), "%s", on_disk(FOLDER "/0011-objects.txt"));
    static char all[300000];
    FILE *f = fopen(p, "r");
    all[fread(all, 1, sizeof(all) - 1, f)] = 0, fclose(f);
    assert(strstr(all, "/LeftSaber/Blade ???") && strstr(all, "parts: MeshRenderer missing MeshRenderer") && strstr(all, "3000 points") && strstr(all, "shader Custom/Glow (NOT SUPPORTED)")
        && strstr(all, "_Color 1.00 0.50 0.00 0.25") && strstr(all, "_MainTex Dots 3000x3000") && strstr(all, "keywords GLOW_ON") && strstr(all, "material: none") && !strstr(all, "_Bump"));

    // Everything, and more than there is room for.
    objects.now = 2, many = 2100, closer.now = 0, renders = 0, frames(60 * 11, 0, 0);
    snprintf(p, sizeof(p), "%s", on_disk(FOLDER "/0012-objects.txt"));
    assert(!stat(p, &st) && st.st_size <= 256 * 1024 && st.st_size > 250000 && renders <= 2);
    f = fopen(p, "r"), all[fread(all, 1, sizeof(all) - 1, f)] = 0, fclose(f);
    assert(strstr(all, "(cut off here)") && strlen(all) == (size_t)st.st_size);
    many = 0, objects.now = 0;

    // The next start of the game goes on with the numbers.
    const int before = g_round;
    g_round = -1, next_round();
    assert(g_round == before + 1);

    // What can be missing in a scene.
    int had = files();
    no_camera = true, take(SHOT_VIEW), take(SHOT_NOTE), no_camera = false;
    no_copy = true, take(SHOT_VIEW), no_copy = false;
    no_picture = true, take(SHOT_VIEW), no_picture = false;
    active_target = &camera, no_texture = true, take(SHOT_VIEW), no_texture = false;
    assert(!temporary && active_target == &camera && !copy_smooth.alive);
    active_target = NULL;
    no_file = true, take(SHOT_VIEW), no_file = false;
    own_camera = true, renders = 0, take(SHOT_VIEW), own_camera = false;
    assert(!renders);  // The game's own camera is never used.
    sabers.active = false, take(SHOT_LEFT), sabers.active = true;
    top[1].alive = NULL, take(SHOT_RIGHT), top[1].alive = &T_OTHER;
    for (int i = 0; i < 3; i++) note[i].active = false;
    take(SHOT_NOTE), objects.now = 1, write_list(), objects.now = 0;
    assert(files() == had + 1 && !temporary && !active_target);

    // New controllers after a change of scene.
    when.now = 0, hand[0].alive = NULL, searches = 0, frames(60, 1, 1);
    assert(searches <= 2);
    hand[0].alive = &T_OTHER, hand[0].active = false;
    frames(150, 1, 1);
    assert(!renders);  // A controller left over from a previous scene does not count.
    hand[0].active = true;

    // Its messages: errors with their place, each once, and the game always gets them.
    messages.now = 1, frames(2, 0, 0);
    assert(wants == 1);
    hk_message(text("Shader broken"), text("Foo:Bar()\n"), 0, true, NULL), hk_message(text("Shader broken"), NULL, 0, true, NULL);
    hk_message(text("careful"), NULL, 2, true, NULL), hk_message(text("elsewhere"), NULL, 0, false, NULL), hk_message(NULL, NULL, 4, true, NULL);
    const char *at = strstr(journal, "game ERROR: Shader broken\n    from Foo:Bar() \n");
    assert(at && !strstr(strchr(at, '\n'), "Shader broken") && !strstr(journal, "careful") && !strstr(journal, "elsewhere") && messages_seen == 5);
    messages.now = 2, hk_message(text("careful"), NULL, 2, true, NULL), hk_message(text("hello"), NULL, 3, true, NULL);
    assert(strstr(journal, "game warns: careful") && !strstr(journal, "hello"));
    on.now = 0, hk_message(text("later"), NULL, 0, true, NULL);
    assert(!strstr(journal, "later") && messages_seen == 8);

    puts("all good");
}
