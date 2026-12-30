#include <assert.h>
#include <math.h>
#include <stdio.h>
#define MOD_ID "tweaks"
#define MOD_VERSION "test"
#include "../mods/tweaks/mod.c"
static int calls, sparkles, explosions;
static float lasts;
static uint32_t color;
static void spawn(void *self, struct vec3 p, struct vec3 n, struct vec3 s, float speed, struct vec3 move, struct color32 c, int a, int b, float life, const void *method) {
    (void)self; (void)p; (void)n; (void)s; (void)move; (void)method;
    assert(speed == 5);
    calls++, sparkles = a, explosions = b, lasts = life, color = c.rgba;
}
static void cut(int a, int b, int c) {
    const struct vec3 v = {0};
    sparkles_.option.now = a / 10, explosions_.option.now = b / 10, life_.option.now = c / 10 - 1;
    hk_sparks(NULL,v,v,v,5,v,(struct color32){0x80112233},11,7,.2f,NULL);
}
int main(void) {
    o_sparks = spawn;
    assert(orb_number(&sparkles_) == 100 && orb_number(&explosions_) == 100 && orb_number(&life_) == 100);
    cut(100,100,100), assert(calls == 1 && sparkles == 11 && explosions == 7 && fabsf(lasts - .2f) < 1e-6f && color == 0x80112233);
    cut(0,0,100), assert(calls == 1);
    cut(0,300,50), assert(calls == 2 && !sparkles && explosions == 21 && fabsf(lasts - .1f) < 1e-6f);
    cut(50,0,500), assert(sparkles == 6 && !explosions && fabsf(lasts - 1) < 1e-6f);
    rainbow.now = 1;
    for (int i = 0; i < 50; i++) {  // Always a full color, never the last one again, and as solid as before.
        const uint32_t was = color;
        cut(100,100,100);
        int most = 0, least = 255;
        for (int k = 0; k < 3; k++) { const int one = color >> 8 * k & 255; most = one > most ? one : most, least = one < least ? one : least; }
        assert(color != was && color >> 24 == 0x80 && most == 255 && !least);
    }
    puts("cut particles: all good");
}
