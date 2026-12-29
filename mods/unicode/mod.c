// Unicode: characters that the game's fonts don't have, such as Chinese, Korean, Cyrillic, symbols and emoji, instead of empty boxes.
// The place is that of Unicode for Quest by Metalit (MIT, LICENSE.upstream), 6faf283: TMP_Text.GetTextElement, when the game itself finds nothing. Android draws the
// characters there. Here the game's own font engine does it, as in BeatSaberMarkupLanguage for PC, with the fonts of the PS4 and two small free ones for the rest.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_helpers.h"

#define MINE ORB_HOME "/fonts"
enum { SIZE = 64, ROOM = 7, SHEET = 1024 };  // How large a character is drawn, the space around it for its soft edge, and the size of a texture with many of them.
#define SCALE 0.8f                           // The game's font is narrow and low: others are made smaller to fit in the line.

enum { LATIN, JAPANESE, KOREAN, CHINESE, ARABIC, MORE, EMOJI, FONTS };
static struct font {
    const char *file;
    bool tried;
    void *asset;
} g_font[FONTS] = { { "SST-Medium.otf" }, { "SSTJpPro-Regular.otf" }, { "SCEPS4Yoongd-Medium.otf" }, { "DFHEI5-SONY.ttf" }, { "SSTArabic-Medium.otf" }, { "more.ttf" }, { "emoji.ttf" } };
static void *g_asset[FONTS];  // The same again for BS_KEEP.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const unsigned char more[] = {
#embed "more.ttf"
}, emoji[] = {
#embed "emoji.ttf"
};
#pragma clang diagnostic pop

#define METHODS(X) \
    X(find, "TMPro.TMP_FontAssetUtilities", "GetCharacterFromFontAsset", 6) X(create, "TMPro.TMP_FontAsset", "CreateFontAsset", 8) X(font_new, "UnityEngine.Font", ".ctor", 1) \
    X(engine_load, "UnityEngine.TextCore.LowLevel.FontEngine", "LoadFontFace_With_Size_And_FaceIndex_Internal", 3) X(shader_now, "TMPro.ShaderUtilities", "get_ShaderRef_MobileSDF", 0) \
    X(mat_copy, "UnityEngine.Material", "CreateWithMaterial", 2) X(mat_shader, "UnityEngine.Material", "get_shader", 0) X(mat_float, "UnityEngine.Material", "SetFloatImpl", 2) \
    X(mat_tex, "UnityEngine.Material", "SetTextureImpl", 2) X(shader_id, "UnityEngine.Shader", "PropertyToID", 1) X(flags, "UnityEngine.Object", "set_hideFlags", 1)
#define FIELDS(X) \
    X(material, "TMPro.TMP_Asset", "material") X(face, "TMPro.TMP_FontAsset", "m_FaceInfo") X(sheets, "TMPro.TMP_FontAsset", "m_AtlasTextures") \
    X(normal, "TMPro.TMP_FontAsset", "normalStyle") X(bold, "TMPro.TMP_FontAsset", "boldStyle") X(points, "UnityEngine.TextCore.FaceInfo", "m_PointSize") \
    X(scale, "UnityEngine.TextCore.FaceInfo", "m_Scale") X(line, "UnityEngine.TextCore.FaceInfo", "m_LineHeight") X(up, "UnityEngine.TextCore.FaceInfo", "m_AscentLine") \
    X(cap, "UnityEngine.TextCore.FaceInfo", "m_CapLine") X(mean, "UnityEngine.TextCore.FaceInfo", "m_MeanLine") X(base, "UnityEngine.TextCore.FaceInfo", "m_Baseline") \
    X(down, "UnityEngine.TextCore.FaceInfo", "m_DescentLine")
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
static BsClass *k_font, *k_material, *k_shaders;
static void *(*il2cpp_runtime_invoke)(BsMethod *, void *, void **, void **);
static void *(*il2cpp_class_get_field_from_name)(BsClass *, const char *);
static void (*il2cpp_field_static_set_value)(void *, void *);

// An error in the game's code comes back as NULL here, instead of ending the game.
static void *ask(BsMethod *m, void *self, void **with) {
    void *thrown = NULL, *out = il2cpp_runtime_invoke(m, self, with, &thrown);
    return thrown ? NULL : out;
}

// ---------------------------------------------------------------- a font

static bool there(const char *path) {
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd >= 0) sceKernelClose(fd);
    return fd >= 0;
}
static bool put(const char *path, const unsigned char *data, size_t size) {  // Written once, and again with another version.
    int fd = sceKernelOpen(path, 0, 0);
    const int64_t had = fd < 0 ? -1 : (int64_t)sceKernelLseek(fd, 0, 2);
    if (fd >= 0) sceKernelClose(fd);
    if (had == (int64_t)size) return true;
    bs_folder(MINE);
    if ((fd = bs_create(path)) < 0) return false;
    size_t done = 0;
    for (int64_t n; done < size && (n = (int64_t)sceKernelWrite(fd, data + done, size - done)) > 0;) done += (size_t)n;
    sceKernelClose(fd);
    return done == size;
}
static bool locate(int i, char *out, size_t room) {
    snprintf(out, room, MINE "/%s", g_font[i].file);
    if (i == MORE) return put(out, more, sizeof(more));
    if (i == EMOJI) return put(out, emoji, sizeof(emoji));
    if (there(out)) return true;  // Put there by the player.
    snprintf(out, room, "/preinst/common/font/%s", g_font[i].file);
    if (there(out)) return true;
    const char *word = sceKernelGetFsSandboxRandomWord();  // The system's folder has this name for a game.
    snprintf(out, room, "/%s/common/font/%s", word ? word : "system", g_font[i].file);
    return there(out);
}

static int property(const char *name) { return ((int (*)(void *, BsMethod *))*(void *const *)m_shader_id)(il2cpp_string_new(name), m_shader_id); }

// Its material is that of the font it helps, so that it glows, bends and fades like that one, and its lines are as high: a single character must not move the others.
static bool fit(void *asset, void *like) {
    void *from = BS_FIELD(void *, like, f_material), *sheets = BS_FIELD(void *, asset, f_sheets), *sheet = sheets && BS_FIELD(int, sheets, 0x18) > 0 ? BS_FIELD(void *, sheets, 0x20) : NULL;
    if (!bs_alive(from) || !bs_alive(sheet)) return false;
    void *material = il2cpp_object_new(k_material);
    ((void (*)(void *, void *, BsMethod *))*(void *const *)m_mat_copy)(material, from, m_mat_copy);
    if (!bs_alive(material)) return false;
    BS_CODE(m_mat_tex, void, void *, int, void *)(material, property("_MainTex"), sheet, m_mat_tex);
    const struct { const char *name; float value; } set[] = { { "_TextureWidth", SHEET }, { "_TextureHeight", SHEET }, { "_GradientScale", ROOM + 1 },
        { "_WeightNormal", BS_FIELD(float, asset, f_normal) }, { "_WeightBold", BS_FIELD(float, asset, f_bold) } };
    for (int i = 0; i < 5; i++) BS_CODE(m_mat_float, void, void *, int, float)(material, property(set[i].name), set[i].value, m_mat_float);
    BS_SET(asset, f_material, material);
    enum { KEEP = 32 };  // HideFlags.DontUnloadUnusedAsset
    void *all[] = { asset, material, sheet };
    for (int i = 0; i < 3; i++) BS_CODE(m_flags, void, void *, int)(all[i], KEEP, m_flags);

    char *mine = (char *)asset + f_face - 0x10, *theirs = (char *)like + f_face - 0x10;  // The places inside a struct count the header of an object.
    const int points = BS_FIELD(int, theirs, f_points);
    BS_FIELD(float, mine, f_scale) = SCALE;
    if (points <= 0) return true;
    const float by = (float)BS_FIELD(int, mine, f_points) / (float)points * BS_FIELD(float, theirs, f_scale) / SCALE;
    const int lines[] = { f_line, f_up, f_cap, f_mean, f_base, f_down };
    for (int i = 0; i < 6; i++) BS_FIELD(float, mine, lines[i]) = BS_FIELD(float, theirs, lines[i]) * by;
    return true;
}

static void load(int i, void *like) {
    struct font *f = &g_font[i];
    char path[160];
    f->tried = true;
    if (!locate(i, path, sizeof(path))) { bs_log("%s: not on this PS4", f->file); return; }
    // The game has none of the shaders that a new font asks for. That of its own font fits.
    void *shader = bs_alive(BS_FIELD(void *, like, f_material)) ? BS_CODE(m_mat_shader, void *, void *)(BS_FIELD(void *, like, f_material), m_mat_shader) : NULL;
    void *field = il2cpp_class_get_field_from_name(k_shaders, "k_ShaderRef_MobileSDF");
    if (!bs_alive(ask(m_shader_now, NULL, NULL)) && field && bs_alive(shader)) il2cpp_field_static_set_value(field, shader);

    void *font = il2cpp_object_new(k_font);
    ask(m_font_new, font, (void *[]){ il2cpp_string_new(path) });
    if (!bs_alive(font)) { bs_log("%s: the game can't open fonts", path); return; }
    int size = SIZE, room = ROOM, way = 4165, sheet = SHEET, dynamic = 1;  // GlyphRenderMode.SDFAA, AtlasPopulationMode.Dynamic
    bool many = true;
    void *asset = ask(m_create, NULL, (void *[]){ font, &size, &room, &way, &sheet, &sheet, &dynamic, &many });
    if (!bs_alive(asset) || !fit(asset, like)) {
        int face = 0;
        void *error = ask(m_engine_load, NULL, (void *[]){ il2cpp_string_new(path), &size, &face });
        bs_log("%s: the game can't use this font (asset %d, engine error %d)", path, bs_alive(asset), error ? BS_FIELD(int, error, 0x10) : -1);
        return;
    }
    BS_CODE(m_flags, void, void *, int)(font, 32, m_flags);
    f->asset = g_asset[i] = asset;
    BS_KEEP(g_asset);
    bs_log("%s is there for missing characters", path);
}

// ---------------------------------------------------------------- a character

static bool within(uint32_t c, uint32_t from, uint32_t to) { return c >= from && c <= to; }
// Marks that change the emoji before them. Fonts have boxes for them, or nothing.
static bool silent(uint32_t c) { return within(c, 0xFE00, 0xFE0F) || c == 0x200D || c == 0x20E3 || within(c, 0x1F3FB, 0x1F3FF) || within(c, 0xE0000, 0xE01EF); }
static const signed char *fonts_for(uint32_t c) {  // In this order, up to -1. Opening the wrong one takes time.
    static const signed char hangul[] = { KOREAN, JAPANESE, -1 }, arabic[] = { ARABIC, CHINESE, -1 }, ours[] = { MORE, -1 }, letters[] = { LATIN, MORE, JAPANESE, -1 },
        han[] = { JAPANESE, CHINESE, KOREAN, -1 }, pictures[] = { EMOJI, MORE, JAPANESE, -1 }, symbols[] = { JAPANESE, LATIN, MORE, EMOJI, CHINESE, -1 }, none[] = { -1 };
    if (c < 0x80 || within(c, 0xD800, 0xF8FF) || c >= 0xE0000) return none;  // Halves of pairs and private numbers.
    if (within(c, 0x1100, 0x11FF) || within(c, 0x3130, 0x318F) || within(c, 0xA960, 0xA97F) || within(c, 0xAC00, 0xD7FF)) return hangul;
    if (within(c, 0x600, 0x77F) || within(c, 0xFB50, 0xFDFF) || within(c, 0xFE70, 0xFEFF)) return arabic;
    if (within(c, 0x590, 0x5FF) || within(c, 0xE00, 0xE7F) || within(c, 0xFB1D, 0xFB4F) || within(c, 0x1D400, 0x1D7FF) || within(c, 0x2800, 0x28FF)) return ours;
    if (within(c, 0x1F000, 0x1FBFF)) return pictures;
    if (within(c, 0x2E80, 0xA4CF) || within(c, 0xF900, 0xFAFF) || within(c, 0xFE10, 0xFFEF) || within(c, 0x20000, 0x3FFFF)) return han;
    return within(c, 0x2000, 0x2BFF) ? symbols : letters;
}
static void *look(void *asset, uint32_t c) {
    bool fallbacks = false, other = false;
    int style = 0, weight = 400;
    return ask(m_find, NULL, (void *[]){ &c, asset, &fallbacks, &style, &weight, &other });
}

static void *(*o_element)(void *, uint32_t, void *, int, int, bool *, BsMethod *);
static void *hk_element(void *self, uint32_t c, void *asset, int style, int weight, bool *other, BsMethod *method) {
    if (silent(c)) c = 0x200B;  // No width.
    void *found = o_element(self, c, asset, style, weight, other, method);
    if (found || !bs_alive(asset)) return found;
    for (const signed char *i = fonts_for(c); *i >= 0; i++) {
        struct font *f = &g_font[*i];
        if (!f->tried) load(*i, asset);
        if (bs_alive(f->asset) && (found = look(f->asset, c))) return found;
    }
    return NULL;
}

static bool start(void) {
    bool ok = bs_runtime_ready();
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
    ok = ok && (k_font = bs_class("UnityEngine.Font")) && (k_material = bs_class("UnityEngine.Material")) && (k_shaders = bs_class("TMPro.ShaderUtilities"));
    ok = ok && (il2cpp_runtime_invoke = (void *(*)(BsMethod *, void *, void **, void **))orb->runtime("il2cpp_runtime_invoke"));
    ok = ok && (il2cpp_class_get_field_from_name = (void *(*)(BsClass *, const char *))orb->runtime("il2cpp_class_get_field_from_name"));
    ok = ok && (il2cpp_field_static_set_value = (void (*)(void *, void *))orb->runtime("il2cpp_field_static_set_value"));
    return ok && bs_hook("TMPro.TMP_Text", "GetTextElement", 5, (void *)hk_element, (void **)&o_element);
}
ORB_MOD("Unicode", start, NULL)
