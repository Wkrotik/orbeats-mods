// The nine cases of the original's own test (tests/smoothing-state.cpp of SmoothedController 2.0.0, GPL-3.0), then the hooks.
#include <assert.h>
#include <stdio.h>
#define MOD_ID "smoothed-controller"
#define MOD_VERSION "test"
#include "../mods/smoothed-controller/mod.c"

static const float dt = 1.f / 90;
static const struct smoothing_settings normal = { 3, 12, 6 };
static struct vec3 at(float x) { return (struct vec3){ x, 0, 0 }; }
static struct quat turned(float degrees) { return (struct quat){ 0, sinf(degrees / 114.591559f), 0, cosf(degrees / 114.591559f) }; }
static float degrees(struct quat q) { return 114.591559f * atan2f(q.y, q.w); }
static bool near(float a, float b) { return fabsf(a - b) < 2e-2f; }
static int step(struct smoothing *s, float x, float d, struct smoothing_settings set, float delta) { return smooth(s, at(x), turned(d), set, delta); }

static struct { void *head[2]; void *alive; struct vec3 p; struct quat q; } tr = { .alive = &tr };
static struct { void *head[2]; int length; uint16_t text[8]; } name = { .length = 1, .text = { 'C' } };
static struct { void *head[2]; void *alive; } hand[9];
static int sets;
static void *get_name(void *o, const void *m) { (void)o, (void)m; return &name; }
static void *get_tr(void *o, const void *m) { (void)o, (void)m; return &tr; }
static void get_p(void *t, struct vec3 *p, const void *m) { (void)t, (void)m; *p = tr.p; }
static void get_q(void *t, struct quat *q, const void *m) { (void)t, (void)m; *q = tr.q; }
static void set(void *t, struct vec3 *p, struct quat *q, const void *m) { (void)t, (void)m; sets++, tr.p = *p, tr.q = *q; }
static float delta(const void *m) { (void)m; return dt; }
static float tracked;
static void game(void *self, const void *m) { (void)self, (void)m; tr.p = at(tracked), tr.q = turned(0); }
static void nothing(void *self, const void *m) { (void)self, (void)m; }

int main(void) {
    struct smoothing s = { 0 }, o;
    step(&s, 4, 110, normal, dt), assert(near(s.p.x, 4) && near(degrees(s.q), 110));  // The first pose is the tracked one.
    s = (struct smoothing){ 0 }, step(&s, 0, 0, (struct smoothing_settings){ 3, 12, 0 }, dt), step(&s, 10, 90, (struct smoothing_settings){ 3, 12, 0 }, dt), o = s;
    step(&s, 10, 90, (struct smoothing_settings){ 15, 18, 0 }, dt), step(&o, 10, 90, (struct smoothing_settings){ 3, 12, 0 }, dt), assert(s.p.x < o.p.x && degrees(s.q) < degrees(o.q));  // Settings count at once.
    const struct smoothing_settings most = { 20, 20, 0 };
    s = (struct smoothing){ 0 }, step(&s, 0, 0, most, dt), step(&s, 10, 90, most, dt), assert(s.p.x > 0 && s.p.x < 10 && degrees(s.q) > 0 && degrees(s.q) < 90);
    for (int i = 0; i < 900; i++) step(&s, 10, 90, most, dt);
    assert(s.p.x > 9 && degrees(s.q) > 81);  // The most still gets there.
    s = (struct smoothing){ 0 }, step(&s, 0, 0, normal, dt), step(&s, 20, 120, (struct smoothing_settings){ 0, 0, 6 }, dt), assert(near(s.p.x, 20) && near(degrees(s.q), 120));
    step(&s, 20, 120, normal, dt), assert(near(s.p.x, 20) && near(degrees(s.q), 120));  // Nothing pulls back to an old pose.
    s = o = (struct smoothing){ 0 };
    const struct smoothing_settings straight = { 3, 0, 6 };
    step(&s, 0, 0, straight, dt), step(&o, 0, 0, straight, dt);
    for (int i = 0; i < 240; i++) step(&s, 0, 0, straight, dt), step(&o, 0, 90, straight, dt);
    step(&s, 10, 0, straight, dt), step(&o, 10, 90, straight, dt), assert(near(s.p.x, o.p.x));  // It does not matter where the hand points.
    s = (struct smoothing){ 0 }, step(&s, 0, 0, (struct smoothing_settings){ 3, 12, 0 }, dt), step(&s, 10, 0, (struct smoothing_settings){ 3, 12, 0 }, dt), assert(near(s.p.x, 10 * 17 * dt));
    const float odd[] = { -10, 0, 20, 50, INFINITY, NAN };
    for (int i = 0; i < 6; i++) {
        s = (struct smoothing){ 0 }, step(&s, 0, 0, normal, dt), step(&s, 10, 90, (struct smoothing_settings){ odd[i], odd[i], odd[i] }, dt), assert(isfinite(s.p.x) && isfinite(degrees(s.q)));
        if (odd[i] == 20 || odd[i] == 50) continue;
        s = (struct smoothing){ 0 }, step(&s, 0, 0, normal, dt), assert(!step(&s, 10, 90, normal, odd[i]) && near(s.p.x, 10) && near(degrees(s.q), 90));  // Impossible times start anew.
    }
    s = (struct smoothing){ 0 };
    assert(step(&s, 4, 110, normal, dt) == 0 && step(&s, 8, 120, (struct smoothing_settings){ 0, 12, 6 }, dt) == TURN && near(s.p.x, 8));
    assert(step(&s, 10, 140, straight, dt) == MOVE && near(degrees(s.q), 140) && step(&s, 20, 150, (struct smoothing_settings){ 0, 0, 6 }, dt) == 0 && step(&s, 20, 150, normal, dt) == (MOVE | TURN));

    static void *code[6] = { (void *)get_name, (void *)get_tr, (void *)get_p, (void *)get_q, (void *)set, (void *)delta };
    m_name = &code[0], m_tr = &code[1], m_get_p = &code[2], m_get_q = &code[3], m_set = &code[4], m_delta = &code[5];
    o_update = game, o_enable = o_disable = nothing;
    for (int i = 0; i < 9; i++) hand[i].alive = &hand[i];
    hk_update(&hand[0], NULL), assert(!sets);
    tracked = 1, hk_update(&hand[0], NULL), assert(sets == 1 && tr.p.x > 0 && tr.p.x < 1);
    const float held = tr.p.x;
    hk_update(&hand[0], NULL), assert(tr.p.x > held && tr.p.x < 1);
    hk_disable(&hand[0], NULL), hk_enable(&hand[0], NULL), sets = 0, hk_update(&hand[0], NULL), assert(!sets && tr.p.x == 1);  // It comes back where it is.
    tracked = 2, enabled.now = 0, hk_update(&hand[0], NULL), assert(!sets && tr.p.x == 2), enabled.now = 1;
    name.text[0] = 'L', tracked = 0, hk_update(&hand[1], NULL), tracked = 1, hk_update(&hand[1], NULL), assert(!sets && tr.p.x == 1);  // LeftSaber.
    name.text[0] = 'C';
    for (int k = 0; k < 3; k++) for (int i = 0; i < 9; i++) hk_update(&hand[i], NULL);  // More than there is room for.
    hand[0].alive = NULL, hk_update(&hand[0], NULL), hk_update(NULL, NULL);
    _Static_assert(sizeof(position_values) / sizeof(char *) == 21 && sizeof(rotation_values) / sizeof(char *) == 21 && sizeof(threshold_values) / sizeof(char *) == 16, "steps");
    puts("nine cases of the original and the hooks: all good");
}
