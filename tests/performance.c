#define MOD_ID "performance"
#define MOD_VERSION "test"
#include "../mods/performance/mod.c"
#include <assert.h>

static char logged[200];
static void quiet(const char *id, const char *line) { (void)id; snprintf(logged, sizeof logged, "%s", line); }
static struct quality { float scale; int mirror, aa, walls, glow; char smoke, distortion, burn; int waves; } seen;
static void observe(void *self, char *settings, int scene, const void *method) {
    (void)self; (void)scene; (void)method;
    memcpy(&seen, settings, sizeof seen);
}
int main(void) {
    const struct orb_api api = { .log = quiet };
    orb = &api;
    f_scale = 0; f_mirror = 4; f_smoothing = 8; f_walls = 12; f_effect = 16; f_smoke = 20; f_distortion = 21; f_burn = 22; f_waves = 24;
    o_apply = observe;
    const struct quality original = {1, 3, 4, 2, 1, 1, 1, 1, 5};
    mirror.now = smoothing.now = walls.now = 2;
    glow.now = smoke.now = distortion.now = 0;
    const int modes[] = {STOCK, BALANCED, FAST, 6, 0, 1, 2, 3, 4, 5};
    const float scales[] = {1, .9f, .8f, 1.2f, 1, .9f, .8f, .7f, .6f, 1.1f};
    for (int i = 0; i < resolution.count; ++i) {
        _Alignas(8) char bytes[SIZE] = {0};
        memcpy(bytes, &original, sizeof original);
        resolution.now = modes[i];
        hk_apply(NULL, bytes, 0, NULL);
        assert(strstr(logged, "sent to game:") && strstr(logged, i == 0 ? "smoke 1" : "smoke 0"));
        assert(!memcmp(bytes, &original, sizeof original) && seen.scale == scales[i]);
        assert(seen.mirror == (i == 0 ? 3 : i < 3 ? 0 : 1) && seen.smoke == (i == 0));
        assert(seen.aa == (i < 2 ? 4 : i == 2 ? 0 : 2) && seen.walls == (i < 2 ? 2 : i == 2 ? 0 : 1));
        assert(seen.burn == (i != 2) && seen.waves == (i == 2 ? 0 : 5));
        assert(seen.glow == (i < 2) && seen.distortion == (i < 2));
    }
    puts("performance: all good");
}
