// Fonts are opened when a character needs them, in the right order, once, and a font that can't be used does no harm.
#define MOD_ID "unicode"
#define MOD_VERSION "test"
#include <math.h>
#include "game.h"
#include "../mods/unicode/mod.c"

static int fonts, refused;
static bool broken, throwing, shader_there;
static char opened[2000];
static uint32_t last;
static void font_new(void *font, void *path) {
    struct stat s;
    fonts++, strcat(strcat(opened, game_text(path)), "\n");
    assert(!stat(on_disk(game_text(path)), &s) && s.st_size > 0);
    ((struct object *)font)->alive = font, AT(font, "UnityEngine.Font", "path", void *) = path;
}
static void *create(void *font, int size, int room, int way, int wide, int high, int dynamic, bool many) {
    assert(font && size == 64 && room == 7 && way == 4165 && wide == 1024 && high == 1024 && dynamic == 1 && many);
    if (broken) return refused++, NULL;
    void *asset = game_new("TMPro.TMP_FontAsset"), *sheets = game_array(NULL, 1);
    ITEM(sheets, 0, void *) = game_new("sheet"), AT(asset, "TMPro.TMP_FontAsset", "m_AtlasTextures", void *) = sheets;
    BS_FIELD(int, (char *)asset + f_face - 0x10, f_points) = 64, AT(asset, "TMPro.TMP_FontAsset", "font", void *) = font;
    return asset;
}
static const char *file_of(void *asset) { const char *path = game_text(AT(AT(asset, "TMPro.TMP_FontAsset", "font", void *), "UnityEngine.Font", "path", void *)); return strrchr(path, '/') + 1; }
static void *find(uint32_t c, void *asset, bool fallbacks, int style, int weight) {  // What each font has.
    const char *file = file_of(asset);
    assert(!fallbacks && !style && weight == 400);
    const bool has = !strcmp(file, "SST-Medium.otf") ? c == 0x416 : !strcmp(file, "SSTJpPro-Regular.otf") ? c == 0x3042 || c == 0x2605 : !strcmp(file, "DFHEI5-SONY.ttf") ? c == 0x4EEC : !strcmp(file, "emoji.ttf") ? c == 0x1F525 : c == 0xAC00 || c == 0xE01;
    return has ? asset : NULL;
}
static int none(void) { return 1; }
static void *invoke(const void *method, void *self, void **with, void **thrown) {
    const struct game_method *m = method;
    if (throwing) return *thrown = game_new("System.Exception"), NULL;
    if (method == m_font_new) return ((void (*)(void *, void *))m->code)(self, with[0]), NULL;
    if (method == m_create) return ((void *(*)(void *, int, int, int, int, int, int, bool))m->code)(with[0], *(int *)with[1], *(int *)with[2], *(int *)with[3], *(int *)with[4], *(int *)with[5], *(int *)with[6], *(bool *)with[7]);
    if (method == m_find) return ((void *(*)(uint32_t, void *, bool, int, int))m->code)(*(uint32_t *)with[0], with[1], *(bool *)with[2], *(int *)with[3], *(int *)with[4]);
    if (method == m_shader_now) return shader_there ? game_new("UnityEngine.Shader") : NULL;
    assert(method == m_engine_load);
    void *error = game_new("System.Int32");
    return BS_FIELD(int, error, 0x10) = none(), error;
}
static void set_static(void *field, void *value) { assert(field && value), shader_there = true; }
static void *static_field(void *cls, const char *name) { assert(!strcmp(cls, "TMPro.ShaderUtilities") && !strcmp(name, "k_ShaderRef_MobileSDF")); return (void *)name; }
static void *runtime(const char *name) {
    return !strcmp(name, "il2cpp_runtime_invoke") ? (void *)invoke : !strcmp(name, "il2cpp_field_static_set_value") ? (void *)set_static : !strcmp(name, "il2cpp_class_get_field_from_name") ? (void *)static_field : game_runtime(name);
}
static void *own(void *self, uint32_t c, void *asset, int style, int weight, bool *other) { (void)self, (void)style, (void)weight, assert(asset), last = c, *other = false; return c < 0x80 || c == 0x200B ? asset : NULL; }
static void copy(void *material, void *from) { assert(from), ((struct object *)material)->alive = material; }
static float gradient;
static int id_of(void *name) { return !strcmp(game_text(name), "_GradientScale") ? 7 : 8; }
static void set_float(void *material, int id, float v) { assert(material); if (id == 7) gradient = v; }
static void *shader_of(void *material) { assert(material); return game_new("UnityEngine.Shader"); }

static void *game_font;
static const char *shows(uint32_t c) {
    bool other = true;
    void *found = ((void *(*)(void *, uint32_t, void *, int, int, bool *, void *))game_code("TMPro.TMP_Text", "GetTextElement"))(game_font, c, game_font, 3, 700, &other, NULL);
    assert(!other);
    return !found ? "" : found == game_font ? "game" : file_of(found);
}
static void console_font(const char *folder, const char *name) {
    char path[300], *slash;
    snprintf(path, sizeof(path), "%s%s/%s", disk, folder, name);
    for (slash = path + strlen(disk) + 1; (slash = strchr(slash, '/')); *slash++ = '/') *slash = 0, mkdir(path, 0777);
    FILE *f = fopen(path, "w");
    assert(f), fputs("font", f), fclose(f);
}

int main(void) {
    assert(mkdtemp(disk));
    static struct orb_api api;
    api = game_api, api.runtime = runtime, orb = &api;
    DEF("UnityEngine.Font", ".ctor", 1, font_new), DEF("TMPro.TMP_FontAsset", "CreateFontAsset", 8, create), DEF("TMPro.TMP_FontAssetUtilities", "GetCharacterFromFontAsset", 6, find);
    DEF("TMPro.TMP_Text", "GetTextElement", 5, own), DEF("UnityEngine.Material", "CreateWithMaterial", 2, copy), DEF("UnityEngine.Shader", "PropertyToID", 1, id_of);
    DEF("UnityEngine.Material", "SetFloatImpl", 2, set_float), DEF("UnityEngine.Material", "get_shader", 0, shader_of);
    assert(start());
    game_font = game_new("TMPro.TMP_FontAsset"), AT(game_font, "TMPro.TMP_Asset", "material", void *) = game_new("UnityEngine.Material");
    char *face = (char *)game_font + f_face - 0x10;
    BS_FIELD(int, face, f_points) = 32, BS_FIELD(float, face, f_scale) = 1, BS_FIELD(float, face, f_up) = 30, BS_FIELD(float, face, f_down) = -10;
    console_font("/preinst/common/font", "SST-Medium.otf"), console_font("/abcdef/common/font", "SSTJpPro-Regular.otf"), console_font("/data/orbeats/fonts", "DFHEI5-SONY.ttf");

    // What the game has stays with the game, and nothing is opened for it.
    assert(!strcmp(shows('A'), "game") && !fonts && last == 'A');
    assert(!strcmp(shows(0xFE0F), "game") && last == 0x200B && !strcmp(shows(0x200D), "game") && !strcmp(shows(0x1F3FD), "game") && !fonts);
    assert(!strcmp(shows(0xE123), "") && !strcmp(shows(0xD83D), "") && !fonts);
    // Each font when it is needed, from the three places, and only once.
    assert(!strcmp(shows(0x416), "SST-Medium.otf") && fonts == 1 && shader_there && gradient == 8);
    assert(!strcmp(shows(0x416), "SST-Medium.otf") && fonts == 1);
    assert(!strcmp(shows(0x3042), "SSTJpPro-Regular.otf") && fonts == 2 && !strcmp(shows(0x2605), "SSTJpPro-Regular.otf") && fonts == 2);
    assert(!strcmp(shows(0x4EEC), "DFHEI5-SONY.ttf") && fonts == 3);
    assert(strstr(opened, "/preinst/common/font/SST-Medium.otf\n") && strstr(opened, "/abcdef/common/font/SSTJpPro-Regular.otf\n") && strstr(opened, "/data/orbeats/fonts/DFHEI5-SONY.ttf\n"));
    // Those of the mod are written first.
    assert(!strcmp(shows(0x1F525), "emoji.ttf") && fonts == 4 && !strcmp(shows(0xE01), "more.ttf") && fonts == 5);
    struct stat s;
    assert(!stat(on_disk("/data/orbeats/fonts/emoji.ttf"), &s) && s.st_size == sizeof(emoji) && !stat(on_disk("/data/orbeats/fonts/more.ttf"), &s) && s.st_size == sizeof(more));
    // The lines are as high as those of the game's font, whatever the size: 30 of 32 are 60 of 64, at 0.8 it is 75.
    for (int i = 0; i < FONTS; i++) {
        if (!g_font[i].asset) continue;
        char *mine = (char *)g_font[i].asset + f_face - 0x10;
        assert(fabsf(BS_FIELD(float, mine, f_up) - 75) < 0.01f && fabsf(BS_FIELD(float, mine, f_down) + 25) < 0.01f && fabsf(BS_FIELD(float, mine, f_scale) - 0.8f) < 1e-6f && game_kept(g_font[i].asset));
        assert(AT(g_font[i].asset, "TMPro.TMP_Asset", "material", void *) && AT(g_font[i].asset, "TMPro.TMP_Asset", "material", void *) != AT(game_font, "TMPro.TMP_Asset", "material", void *));
    }
    // A font that this PS4 does not have: asked for once, then the next one. Nobody has this character: the game's box.
    assert(!strcmp(shows(0xAC00), "") && strstr(game_log, "SCEPS4Yoongd-Medium.otf: not on this PS4") && fonts == 5);
    const size_t logged = strlen(game_log);
    assert(!strcmp(shows(0xAC00), "") && !strcmp(shows(0x9999), "") && strlen(game_log) == logged);
    // The game can't use the font, or fails altogether.
    memset(g_asset, 0, sizeof(g_asset));
    for (int i = 0; i < FONTS; i++) g_font[i].asset = NULL, g_font[i].tried = false;
    broken = true, assert(!strcmp(shows(0x416), "") && refused == 3 && strstr(game_log, "SST-Medium.otf: the game can't use this font (asset 0, engine error 1)"));
    assert(!strcmp(shows(0x416), "") && refused == 3);
    for (int i = 0; i < FONTS; i++) g_font[i].tried = false;
    throwing = true, assert(!strcmp(shows(0x416), "") && strstr(game_log, "the game can't open fonts") && !strcmp(shows('B'), "game"));
    puts("unicode: all good");
}
