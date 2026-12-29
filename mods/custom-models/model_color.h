// Colour inputs to the game's particle shader, shared by notes and sabers.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "bsm.h"

struct color { float r, g, b, a; };

static struct color note_tint(struct color c, float strength) {
    // Some notes ask for 4x. Keep the hue instead of clipping channels separately.
    float peak = fmaxf(c.r, fmaxf(c.g, c.b));
    if (strength < 0) strength = 1;
    if (strength * peak > 1) strength = 1 / peak;
    return (struct color){ c.r * strength, c.g * strength, c.b * strength, c.a };
}

static struct color hand_tint(const struct bsm_mat *m, struct color c) {
    float fixed = ((m->custom >> BSM_FIXED_SHIFT) & 255) / 255.0f;
    return (struct color){ c.r * (1 - fixed) + m->color[0] * fixed, c.g * (1 - fixed) + m->color[1] * fixed,
                           c.b * (1 - fixed) + m->color[2] * fixed, m->color[3] };
}

// Only live hand-colour surfaces. Fixed trim, bombs and transparent effects
// keep their authored colours. The particle shader writes bloom separately.
enum model_tone { BALANCED_TONE, ORIGINAL_TONE, VIVID_TONE, LOW_BLOOM_TONE, SOFT_TONE, TONES };
static struct color model_tint(const struct bsm_mat *m, struct color hand, enum model_tone tone) {
    struct color c = hand_tint(m, hand);
    if (tone == ORIGINAL_TONE || m->kind > BSM_GLOW) return c;
    // Map-colour mode: retain the live RGB ratios even with a white diffuse
    // base or an HDR colour, and leave headroom for additive lighting.
    if (tone == LOW_BLOOM_TONE) {
        float scale = 0.8f / fmaxf(1, fmaxf(hand.r, fmaxf(hand.g, hand.b)));
        return (struct color){hand.r * scale, hand.g * scale, hand.b * scale, c.a};
    }
    // A white diffuse base (e.g. Bliss) can overwhelm the hand colour. Keep
    // some shading but limit the neutral contribution on colourable parts.
    float fixed = ((m->custom >> BSM_FIXED_SHIFT) & 255) / 255.0f;
    float mix = tone == VIVID_TONE ? 1 : fixed > 0.25f ? 1 - 0.25f / fixed : 0;
    c.r += (hand.r - c.r) * mix;
    c.g += (hand.g - c.g) * mix;
    c.b += (hand.b - c.b) * mix;
    float peak = fmaxf(c.r, fmaxf(c.g, c.b));
    float gain = tone == SOFT_TONE ? 0.7f : tone == VIVID_TONE && peak > 0 ? fminf(2, 1 / peak) : 1;
    c.r *= gain; c.g *= gain; c.b *= gain;
    return c;
}

static struct color shader_tint(const struct bsm_mat *m, struct color c) {
    if (m->kind == BSM_MATTE) c.a = 1;
    if (m->kind == BSM_GLOW) {
        // Alpha carries bloom but also multiplies RGB. Limit RGB compensation without turning a faint glow into full bloom.
        c.a = m->glow > 0 ? fmaxf(0.05f, m->glow) : 1;
        c.r /= c.a; c.g /= c.a; c.b /= c.a;
    }
    return c;
}

static struct color model_shader_tint(const struct bsm_mat *m, struct color hand, enum model_tone tone) {
    struct bsm_mat surface = *m;
    if (tone != ORIGINAL_TONE && m->kind == BSM_GLOW)
        surface.glow = fminf(m->glow, tone == LOW_BLOOM_TONE ? 0.05f : tone == SOFT_TONE ? 0.15f : 0.45f);
    return shader_tint(&surface, model_tint(m, hand, tone));
}
