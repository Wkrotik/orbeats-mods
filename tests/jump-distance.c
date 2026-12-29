#include <assert.h>
#define MOD_ID "jump-distance"
#define MOD_VERSION "test"
#include "../mods/jump-distance/mod.c"
int main(void) {
    assert(bounded(0, 12, 1) == 0 && bounded(.3f, 0, 1) == .3f);
    assert(bounded(.3f, 12, 0) == .3f && bounded(.3f, 12, 1) == .5f);
    assert(bounded(.9f, 24, 2) == .5f && bounded(.5f, 18, 3) == .5f);
    assert(bounded(.3f, 16, 3) == .5f && bounded(.9f, 20, 3) == .5f);
    puts("QuestJDFixer half distance limits checked");
}
