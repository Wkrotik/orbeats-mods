// Where the sabers go, and that nothing adds up when the game or the player moves them again.
#include <assert.h>
#include <stdio.h>
#define MOD_ID "saber-offset"
#define MOD_VERSION "test"
#include "../mods/saber-offset/mod.c"

static struct { void *head[2]; void *alive; struct pose at; } anchor[2] = { { .alive = &anchor }, { .alive = &anchor } };
static struct { int node; void *anchor; } hand[2];
static int sets;
static void get_p(void *t, struct vec3 *out, const void *m) { (void)m; *out = ((__typeof__(&anchor[0]))t)->at.p; }
static void get_q(void *t, struct quat *out, const void *m) { (void)m; *out = ((__typeof__(&anchor[0]))t)->at.q; }
static void set(void *t, struct vec3 *p, struct quat *q, const void *m) { (void)m; sets++, ((__typeof__(&anchor[0]))t)->at = (struct pose){ *p, *q }; }
static void update(void *self, const void *m) { (void)self, (void)m; }
static void *code_get_p = (void *)get_p, *code_get_q = (void *)get_q, *code_set = (void *)set;
static bool near3(struct vec3 a, float x, float y, float z) { return fabsf(a.x - x) < 1e-4f && fabsf(a.y - y) < 1e-4f && fabsf(a.z - z) < 1e-4f; }
static void frame(void) { for (int i = 0; i < 2; i++) hk_update(&hand[i], NULL); }

int main(void) {
    _Static_assert(sizeof(forward_values) / sizeof(char *) == 81 && sizeof(tilt_values) / sizeof(char *) == 73, "steps");
    assert(!strcmp(forward_values[NO_SHIFT], "0 cm") && !strcmp(tilt_values[NO_TURN], "0°") && !strcmp(forward_values[41], "+0.5 cm") && !strcmp(tilt_values[0], "-90°"));
    m_get_p = &code_get_p, m_get_q = &code_get_q, m_set = &code_set, o_update = update;
    f_node = 0, f_anchor = (int)((char *)&hand[0].anchor - (char *)&hand[0]);
    const float r = sqrtf(0.5f);
    for (int i = 0; i < 2; i++) hand[i].node = 4 + i, hand[i].anchor = &anchor[i], anchor[i].at = (struct pose){ { 0, 0, 0 }, { 0, 0, 0, 1 } };
    frame(), frame();
    assert(!sets);  // Nothing is chosen, so nothing is touched.
    out.now = NO_SHIFT + 10, forward.now = NO_SHIFT - 4;
    for (int i = 0; i < 100; i++) frame();
    assert(sets == 2 && near3(anchor[0].at.p, -0.05f, 0, -0.02f) && near3(anchor[1].at.p, 0.05f, 0, -0.02f));
    // Tilted up by 90 degrees the blade points up; turned outwards it points to the side of its hand.
    tilt.now = NO_TURN + 36, frame();
    for (int i = 0; i < 2; i++) assert(near3(rotated(anchor[i].at.q, (struct vec3){ 0, 0, 1 }), 0, 1, 0));
    tilt.now = NO_TURN, turn.now = NO_TURN + 36, frame();
    assert(near3(rotated(anchor[0].at.q, (struct vec3){ 0, 0, 1 }), -1, 0, 0) && near3(rotated(anchor[1].at.q, (struct vec3){ 0, 0, 1 }), 1, 0, 0));
    turn.now = NO_TURN, roll.now = NO_TURN + 36, frame();
    assert(near3(rotated(anchor[0].at.q, (struct vec3){ 0, 1, 0 }), -1, 0, 0) && near3(rotated(anchor[1].at.q, (struct vec3){ 0, 1, 0 }), 1, 0, 0));
    roll.now = NO_TURN, hands.now = 1, frame();
    assert(near3(anchor[0].at.p, -0.05f, 0, -0.02f) && near3(anchor[1].at.p, 0, 0, 0));
    // The game places it again, turned: the shift follows the blade.
    hands.now = 0, anchor[1].at = (struct pose){ { 1, 2, 3 }, { 0, r, 0, r } }, frame(), frame();
    assert(near3(anchor[1].at.p, 1 - 0.02f, 2, 3 - 0.05f));
    out.now = forward.now = NO_SHIFT, frame();
    assert(near3(anchor[1].at.p, 1, 2, 3) && near3(anchor[0].at.p, 0, 0, 0));
    anchor[0].alive = NULL, sets = 0, up.now++, hand[1].node = 3, frame();
    assert(!sets);  // Gone, or not a hand.
    puts("all good");
}
