#include <assert.h>
#define MOD_ID "hitsound-tweaqs"
#define MOD_VERSION "test"
#include "../mods/hitsound-tweaqs/mod.c"
static struct data { int type, hand; } d;
static struct object { void *header[2], *alive, *data; } obj;
static int checks, calls;
static float result;
static bool stock(void *self, void *data, BsMethod *m) { ++checks; return data && d.type != 3; }
static void play(INIT_ARGS) {
    assert(self == &obj && clip == &d && controller == &obj && dsp == 123.25 && ahead == 1 && missed == 2);
    assert(prev == 3 && next == 4 && saber == &obj && wrong && !speed && bad && !m);
    ++calls; result = volume;
}
int main(void) {
    gameplay = offsetof(struct data, type); color = offsetof(struct data, hand); note = offsetof(struct object, data);
    obj.alive = &obj; obj.data = &d; original = stock; original_init = play;
    for (int mode = 0; mode <= 5; ++mode) for (int type = 0; type <= 4; ++type) for (int hand = -1; hand <= 2; ++hand) {
        links.now = mode; d = (struct data){type, hand};
        bool link = type == 3 && (hand == 0 || hand == 1);
        assert(supported(&obj, &d, NULL) == (type != 3 || (link && mode >= 2 && mode <= 4)));
        init(&obj, &d, &obj, 123.25, 1, 2, 3, 4, &obj, true, .5f, false, true, NULL);
        assert(result == (!link ? .5f : mode == 2 ? .25f : mode == 3 ? .4f : .5f));
    }
    assert(checks == 120 && calls == 120 && !supported(&obj, NULL, NULL));
}
