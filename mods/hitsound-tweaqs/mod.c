// Chain_Element_Hitsound and Chain_Element_Volume_Multiplier from NSGolova/HitsoundTweaqs
// v1.0.3 4f64913c95038b8c7afd1774cea6c8074b1f1769. MIT, see LICENSE.upstream.
// Preserve PS4 Init, timing, pitch, and hit detection. Only scale its volume argument.
#include "orbeats_helpers.h"
ORB_CHOICE(links, "Chain link sounds", 0, "Original", "Silent", "50%", "80%", "100%")
static int gameplay, color, note;
static bool link_note(void *data) {
    // CUSA12878 2.04 NoteData.GameplayType: Normal, Bomb, BurstSliderHead, BurstSliderElement.
    return data && BS_FIELD(int, data, gameplay) == 3 && (unsigned)BS_FIELD(int, data, color) <= 1;
}
static bool (*original)(void *, void *, BsMethod *);
static bool supported(void *self, void *data, BsMethod *m) {
    bool stock = original(self, data, m);
    if (links.now < 1 || links.now > 4 || !link_note(data)) return stock;
    return links.now != 1;
}
#define INIT_ARGS void *self, void *clip, void *controller, double dsp, float ahead, float missed, float prev, float next, void *saber, bool wrong, float volume, bool speed, bool bad, BsMethod *m
static void (*original_init)(INIT_ARGS);
static void init(INIT_ARGS) {
    if ((links.now == 2 || links.now == 3) && bs_alive(controller) && link_note(BS_FIELD(void *, controller, note)))
        volume *= links.now == 2 ? .5f : .8f;
    original_init(self, clip, controller, dsp, ahead, missed, prev, next, saber, wrong, volume, speed, bad, m);
}
static bool start(void) {
    gameplay = bs_field("NoteData", "<gameplayType>k__BackingField");
    color = bs_field("NoteData", "<colorType>k__BackingField");
    note = bs_field("NoteController", "_noteData");
    return gameplay >= 0 && color >= 0 && note >= 0 &&
        bs_hook("NoteCutSoundEffectManager", "IsSupportedNote", 1, (void *)supported, (void **)&original) &&
        bs_hook("NoteCutSoundEffect", "Init", 12, (void *)init, (void **)&original_init);
}
ORB_MOD("HitsoundTweaqs", start, &links)
