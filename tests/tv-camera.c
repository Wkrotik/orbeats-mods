// Host check: Camera2 files are read, and the camera goes where the PC mod would put it.
#define MOD_ID "tv-camera"
#define MOD_VERSION "test"
#include <assert.h>
#include "../mods/tv-camera/mod.c"

static struct json_reader r;
static struct cam_config c;
static struct cam_script s;
static char buf[1 << 16];
#define LOAD(json) cam_load(&c, &r, strcpy(buf, json))
#define SCRIPT(json) cam_script_load(&s, &r, strcpy(buf, json))
#define NEAR(a, b) assert(fabsf((a) - (b)) < 1e-3f)
#define VEC(v, a, b, d) do { struct vec q = v; NEAR(q.x, a); NEAR(q.y, b); NEAR(q.z, d); } while (0)

// The options: two rows of text and nothing that needs a picture. One without a picture is a white field.
static void rows(void) {
    const struct bs_setting *row = bsmod_settings_v3.list;
    char value[BS_NAME];
    for (int i = 0; i < 2; i++) {
        assert(row[i].name && row[i].value && row[i].step && !row[i].is_picture && !row[i].is_switch);
        row[i].value(value, sizeof(value));
        assert(!strcmp(value, "Headset view"));
    }
    assert(!row[2].name && sizeof(bsmod_settings_v3.list) / sizeof(*row) == 3);
}

// The options move the two views of the mod, and leave your own files alone.
static void options(void) {
    static struct json_reader reader;
    assert(!cam_load(&g_file[SONG], &reader, strcpy(buf, cam_default_third)));
    strcpy(g_pick[SONG].now, ORB_THIRD_PERSON), assert(changed() && !changed()), tune(SONG);
    const struct cam_config *t = &g_config[SONG], *f = &g_file[SONG];
    assert(t->third && !t->hide && t->keep == ~0u && t->fps == 30);  // At first it is the camera of the file.
    NEAR(t->pos.x, f->pos.x); NEAR(t->pos.y, f->pos.y); NEAR(t->pos.z, f->pos.z); NEAR(t->rot.x, f->rot.x); NEAR(t->rot.y, f->rot.y); NEAR(t->fov, f->fov);
    side.option.now = 0, walls.now = 2, interface.now = 0, face.now = 1, assert(changed()), tune(SONG);
    NEAR(t->pos.x, -5); assert(t->face && t->hide == (1u << 11 | 1u << 25 | 1u << 5));
    assert(!cam_load(&g_file[MENU], &reader, strcpy(buf, cam_default)));
    strcpy(g_pick[MENU].now, ORB_FIRST_PERSON), tune(MENU), t = &g_config[MENU], f = &g_file[MENU];
    NEAR(t->smooth_pos, f->smooth_pos); NEAR(t->smooth_rot, f->smooth_rot); NEAR(t->fov, f->fov); assert(!t->third && !t->face && t->pivot && !t->limit[5][0] && !t->limit[5][1] && !t->pos.z);
    level.now = 0, back.option.now = 20, tune(MENU), assert(isinf(t->limit[5][0]) && t->pos.z == -2);
    strcpy(g_pick[MENU].now, "Mine"), tune(MENU), assert(!memcmp(t, f, sizeof(*t)));
    // It looks at the player from every side.
    for (int i = 0; i < 360; i += 15) {
        const struct vec at = { 3 * sinf((float)i * CAM_RAD), 2.5f, 3 * cosf((float)i * CAM_RAD) }, to = { 0, 1.5f, 0 }, way = quat_turn(cam_look(at, to), (struct vec){ 0, 0, 1 });
        const float far = sqrtf(10);
        NEAR(way.x, -at.x / far); NEAR(way.y, -1 / far); NEAR(way.z, -at.z / far);
        NEAR(euler_of(cam_look(at, to)).z, 0);
    }
    assert(cam_look((struct vec){ 1, 1, 1 }, (struct vec){ 1, 1, 1 }).w == 1);
}

int main(void) {
    rows(), options();
    const struct vec ahead = { 0, 0, 1 };
    // Unity: 90 degrees about y turns forward to the right, about x turns it down; the order is z, x, y.
    VEC(quat_turn(quat_euler((struct vec){ 0, 90, 0 }), ahead), 1, 0, 0);
    VEC(quat_turn(quat_euler((struct vec){ 90, 0, 0 }), ahead), 0, -1, 0);
    VEC(quat_turn(quat_euler((struct vec){ 90, 0, 90 }), (struct vec){ 1, 0, 0 }), 0, 0, 1);
    for (int x = -80; x <= 80; x += 20) for (int y = -170; y <= 170; y += 20) for (int z = -170; z <= 170; z += 20)
        VEC(euler_of(quat_euler((struct vec){ x, y, z })), x, y, z);
    VEC(quat_turn(quat_mix(quat_euler((struct vec){ 0, 0, 0 }), quat_euler((struct vec){ 0, 90, 0 }), 1 / 3.f, true), ahead), .5f, 0, .8660f);

    assert(!LOAD(cam_default));
    assert(!c.third && c.fov == 75 && c.no_msaa && c.pivot && !c.hide && c.keep == ~0u && c.fps == 30 && c.limit[5][0] == 0 && c.limit[5][1] == 0 && isinf(c.limit[4][1]));

    assert(!LOAD(cam_default_third) && c.third && c.fov == 60 && c.pos.z < 0);
    // The player (at 0 0) and a note 10 m ahead are both in the picture, on either side of its middle.
    const float half = atanf(tanf(30 * CAM_RAD) * 16 / 9) / CAM_RAD, player = atan2f(-c.pos.x, -c.pos.z) / CAM_RAD - c.rot.y, note = atan2f(-c.pos.x, 10 - c.pos.z) / CAM_RAD - c.rot.y;
    assert(c.pos.x > 1.5f && player < -5 && player > 10 - half && note > 5 && note < half - 10);
    assert(strlen(cam_old_third) < 1024 && !LOAD(cam_old_third) && c.pos.x == 0.9f);
    assert(!LOAD(cam_default));

    // First person: snaps, then follows smoothly, stays upright, and the offset turns with the head.
    struct cam_pose smooth, p;
    c.pos = (struct vec){ 0, 0, -2 };
    p = cam_follow(&c, &smooth, (struct vec){ 1, 2, 3 }, quat_euler((struct vec){ 0, 90, 40 }), 0, true);
    VEC(p.pos, -1, 2, 3); VEC(euler_of(p.rot), 0, 90, 0);
    p = cam_follow(&c, &smooth, (struct vec){ 2, 2, 3 }, quat_euler((struct vec){ 0, 90, 0 }), .05f, false);
    VEC(smooth.pos, 1.5f, 2, 3);
    cam_follow(&c, &smooth, (struct vec){ 2, 2, 3 }, quat_euler((struct vec){ 0, 90, 0 }), 100, false);
    VEC(smooth.pos, 2, 2, 3);
    c.pivot = false;
    VEC(cam_follow(&c, &smooth, (struct vec){ 1, 2, 3 }, quat_euler((struct vec){ 0, 90, 0 }), 0, true).pos, 1, 2, 1);

    assert(!LOAD("{\"type\":\"Positionable\",\"FOV\":60,\"targetPos\":{\"x\":2,\"y\":3,\"z\":-4},\"targetRot\":{\"x\":0,\"y\":-90,\"z\":0},"
                 "\"visibleObjects\":{\"Walls\":\"Transparent\",\"Notes\":false,\"UI\":false},\"Smoothfollow\":{\"limits\":{\"pos_x\":\"-1:\",\"rot_x\":\"-Infinity:20\"}},"
                 "\"MovementScript\":{\"scriptList\":[\"a\",\"b c\"],\"fromOrigin\":false}}"));
    assert(c.third && c.hide == (1u << 25 | 1u << 8 | 1u << 5) && c.nscripts == 2 && !strcmp(c.script[1], "b c") && !c.no_msaa);
    assert(c.limit[0][0] == -1 && isinf(c.limit[0][1]) && isinf(c.limit[3][0]) && c.limit[3][1] == 20);
    NEAR(cam_limit_angle(50, c.limit[3]), 20); NEAR(cam_limit_angle(-50, c.limit[3]), 310);
    VEC(cam_place(&c, NULL, 0).pos, 2, 3, -4);
    assert(!LOAD("{\"visibleObjects\":{\"EverythingElse\":false,\"Notes\":\"Hidden\"}}") && c.fov == 90 && !(c.keep & (1u << 8)) && c.keep & 1u << 12 && !(c.keep & 1));

    // Movement scripts: holding, easing, FOV that stays, looping, and starting from the camera's own place.
    assert(!SCRIPT("{\"syncToSong\":true,\"frames\":[{\"position\":{\"x\":0,\"y\":1,\"z\":0},\"FOV\":50},"
                   "{\"position\":{\"x\":4,\"y\":1,\"z\":0},\"rotation\":{\"x\":0,\"y\":90,\"z\":0},\"duration\":2,\"holdTime\":1},"
                   "{\"position\":{\"x\":0,\"y\":1,\"z\":0},\"duration\":2,\"transition\":\"Eased\",\"FOV\":70}]}"));
    assert(s.sync && s.loop && s.count == 3 && s.length == 5);
    p = cam_script_at(&s, 1, 90); VEC(p.pos, 2, 1, 0); NEAR(p.fov, 50); VEC(euler_of(p.rot), 0, 45, 0);
    p = cam_script_at(&s, 2.5f, 90); VEC(p.pos, 4, 1, 0);
    p = cam_script_at(&s, 3.5f, 90); VEC(p.pos, 3.75f, 1, 0); NEAR(p.fov, 51.25f);
    p = cam_script_at(&s, 6, 90); VEC(p.pos, 2, 1, 0);
    s.loop = false; p = cam_script_at(&s, 60, 90); VEC(p.pos, 0, 1, 0); NEAR(p.fov, 70);
    memset(&c, 0, sizeof(c)); c.pos.x = 10; c.rot.y = 90;
    VEC(cam_place(&c, &s, 2).pos, 10, 1, -4);

    // A map has moved the player 800 m to the right and turned them round: the camera sees them as before.
    const struct cam_pose away = { { 800, 2, 0 }, quat_euler((struct vec){ 0, 180, 0 }), 0 };
    p = cam_from(&away, (struct cam_pose){ { 2, 1.5f, -3 }, quat_euler((struct vec){ 0, -30, 0 }), 60 });
    VEC(p.pos, 798, 3.5f, 3); VEC(euler_of(p.rot), 0, 150, 0); NEAR(p.fov, 60);
    cam_into(&away, &p.pos, &p.rot); VEC(p.pos, 2, 1.5f, -3); VEC(euler_of(p.rot), 0, -30, 0);

    assert(!SCRIPT("{\"ActiveInPauseMenu\":\"true\",\"Movements\":[{\"StartPos\":{\"x\":\"1.5\",\"y\":0,\"z\":0,\"FOV\":80},\"StartRot\":{},"
                   "\"EndPos\":{\"x\":3.5,\"y\":0,\"z\":0},\"EndRot\":{},\"Duration\":4,\"Delay\":1,\"EaseTransition\":false}]}"));
    assert(!s.sync && s.count == 2 && s.length == 5);
    p = cam_script_at(&s, 2, 90); VEC(p.pos, 2.5f, 0, 0); NEAR(p.fov, 80);
    assert(!SCRIPT("{\"frames\":[{\"position\":{\"x\":7}}]}")); VEC(cam_script_at(&s, 9, 90).pos, 7, 0, 0);

    assert(LOAD("[]") && LOAD("") && LOAD("{\"type\":\"Attached\"}") && LOAD("{\"MovementScript\":{\"scriptList\":[\"../x\"]}}") && LOAD("{\"Smoothfollow\":{\"limits\":{\"pos_x\":\"2:1\"}}}"));
    assert(SCRIPT("") && SCRIPT("{}") && SCRIPT("[]") && SCRIPT("{\"frames\":[]}") && SCRIPT("{\"frames\":[{\"duration\":-1}]}"));

    // Every cut-off and every damaged copy must be read or refused without a crash.
    srand(1);
    for (size_t i = 0, n = sizeof(cam_default) - 1; i < 20000; i++) {
        size_t len = i < n ? i : n;
        char *copy = malloc(len + 1);
        memcpy(copy, cam_default, len); copy[len] = 0;
        if (i >= n) for (int k = 0; k < 4; k++) copy[rand() % len] = (char)(rand() % 128);
        if (!cam_load(&c, &r, copy)) { p = cam_follow(&c, &smooth, (struct vec){ 0, 1, 0 }, quat_euler((struct vec){ 10, 20, 30 }), .01f, i & 1); assert(p.fov >= 1); }
        free(copy);
    }
    puts("camera: all good");
}
