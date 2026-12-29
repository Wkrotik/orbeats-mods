#include <assert.h>
#include <stdio.h>
#define MOD_ID "tweaks"
#define MOD_VERSION "test"
#include "../mods/tweaks/mod.c"
static int calls;
static void spawn(void *self, struct vec3 p, struct vec3 n, struct vec3 s, float speed, struct vec3 move, struct color32 color, int a, int b, float life, const void *method) {
    (void)self; (void)p; (void)n; (void)s; (void)move; (void)color; (void)method;
    const int expected[][2] = {{11,7},{-1,-1},{5,3},{2,1},{11,0},{0,7}};
    assert(a == expected[sparks.now][0] && b == expected[sparks.now][1] && life == .2f && speed == 5);
    calls++;
}
int main(void) {
    struct vec3 v = {0}; o_sparks = spawn;
    for (int i=0; i<6; i++) {
        sparks.now = i;
        hk_sparks(NULL,v,v,v,5,v,(struct color32){0},11,7,.2f,NULL);
    }
    assert(calls == 5);
    puts("six cut particle profiles checked");
}
