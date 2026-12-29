// Adapted from Aeroluna/Heck fb27877b40adbda980307603ffce171017d87144
// Vector4PointDefinition.InterpolatePoints (MIT, see LICENSE.heck).
// Match Quest Tracks: interpolate the hue numerically, not along the shortest arc.
#pragma once
static inline void track_hsv(const float *rgb, float *hsv) {
    int i = rgb[1] > rgb[0] ? 1 : 0;
    if (rgb[2] > rgb[i]) i = 2;
    float v = rgb[i], a = rgb[(i + 1) % 3], b = rgb[(i + 2) % 3];
    float range = v - (a < b ? a : b);
    hsv[0] = hsv[1] = 0; hsv[2] = v;
    if (v && range) {
        hsv[0] = (2 * i + (a - b) / range) / 6;
        if (hsv[0] < 0) hsv[0] += 1;
        hsv[1] = range / v;
    }
}
static inline void track_color(const float *a, const float *b, float t, float *out) {
    float x[3], y[3];
    track_hsv(a, x); track_hsv(b, y);
    for (int i = 0; i < 3; i++) x[i] += (y[i] - x[i]) * t;
    out[3] = a[3] + (b[3] - a[3]) * t;
    float h = x[0] * 6, s = x[1], v = x[2];
    if (!s) { out[0] = out[1] = out[2] = v; return; }
    // Back/elastic easing may go beyond an endpoint. Unity covers one extra sector on each side.
    if (!(h >= -1 && h < 7) || !v) { out[0] = out[1] = out[2] = 0; return; }
    int sector = h < 0 ? -1 : (int)h;
    float f = h - sector;
    if (!(sector & 1)) f = 1 - f;
    float levels[] = {v, v * (1 - s * f), v * (1 - s)};
    static const unsigned char wheel[6][3] = {{0,1,2}, {1,0,2}, {2,0,1}, {2,1,0}, {1,2,0}, {0,2,1}};
    for (int i = 0; i < 3; i++) out[i] = levels[wheel[(sector + 6) % 6][i]];
}
