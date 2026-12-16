#version 450
// SPDX-License-Identifier: GPL-3.0-or-later
// FiveDeck's background: a sunset over the sea with palms in the wind, drawn by this one shader (no textures, one pass).
// Coordinates: p is in units of the screen height, x from the middle, y down from the top.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;
layout(push_constant) uniform Push { vec2 size; float time; float shade; float night; float day; } pc; // shade: 0 plain, 1 dark side for text on the left; night, day: the hour (both 0: sunset)

const float Horizon = 0.715;
vec2 Sun; float SunR; // the sun at sunset and by day, the moon at night
const vec3 Ink = vec3(0.062, 0.035, 0.165);

float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
vec3 hour(vec3 sunset, vec3 night, vec3 day) { return mix(mix(sunset, night, pc.night), day, pc.day); }
vec3 sky(float y) { // y: 0 top .. 1 horizon
    vec3 c = mix(hour(vec3(0.085, 0.060, 0.260), vec3(0.008, 0.012, 0.050), vec3(0.015, 0.215, 0.520)), hour(vec3(0.370, 0.120, 0.540), vec3(0.045, 0.040, 0.170), vec3(0.030, 0.440, 0.720)), smoothstep(0.0, 0.42, y));
    c = mix(c, hour(vec3(0.890, 0.250, 0.530), vec3(0.190, 0.060, 0.360), vec3(0.240, 0.680, 0.830)), smoothstep(0.34, 0.74, y));
    c = mix(c, hour(vec3(1.000, 0.540, 0.350), vec3(0.560, 0.090, 0.480), vec3(0.620, 0.860, 0.840)), smoothstep(0.66, 0.92, y));
    return mix(c, hour(vec3(1.000, 0.790, 0.450), vec3(0.960, 0.240, 0.560), vec3(1.000, 0.920, 0.700)), smoothstep(0.88, 1.0, y));
}
// the city across the bay: coverage in a; its colour in rgb. q: x, height over the horizon
vec4 city(vec2 q, float px, vec3 haze) {
    if (q.y > 0.20 || q.x < -0.40) return vec4(0.0);
    vec4 c = vec4(0.0);
    for (int i = 0; i < 2; ++i) { // the farther row first
        float w = i == 0 ? 0.021 : 0.029, n = floor(q.x / w + float(i) * 0.37), f = fract(q.x / w + float(i) * 0.37), k = hash(vec2(n, 3.7 + float(i) * 9.1));
        float rise = exp(-pow((q.x - 0.52) / 0.17, 2.0)) + 0.45 * exp(-pow((q.x + 0.02) / 0.13, 2.0));
        float tall = (0.014 + (i == 0 ? 0.165 : 0.095) * rise * (0.35 + 0.65 * k)) * step(0.10, hash(vec2(n, 8.0)));
        if (k > 0.80) tall += 0.018 * step(abs(f - 0.5), 0.035) * rise * 2.0; else if (k > 0.55) tall -= 0.008 * step(0.62, f);
        float on = smoothstep(px, -px, q.y - tall) * smoothstep(0.0, 0.04, f) * smoothstep(1.0, 0.96, f);
        if (on <= 0.0) continue;
        vec3 wall = mix(hour(vec3(0.20, 0.07, 0.30), vec3(0.030, 0.022, 0.090), vec3(0.16, 0.36, 0.50)), haze, i == 0 ? 0.34 : 0.10);
        vec2 cell = vec2(f * (i == 0 ? 6.0 : 8.0), q.y / 0.0058), id = floor(cell), in_ = fract(cell);
        float lit = step(0.56, hash(id + vec2(n * 7.0, 2.0 + float(i) * 31.0))) * step(0.22, in_.x) * step(0.30, in_.y) * step(q.y, tall - 0.006) * step(k, 0.97);
        lit *= 0.75 + 0.25 * sin(pc.time * 0.3 + hash(id + n) * 40.0);
        vec3 lamp = mix(vec3(1.0, 0.78, 0.42), k > 0.6 ? vec3(0.35, 0.90, 1.0) : vec3(1.0, 0.42, 0.72), step(0.80, hash(id.yy + n)));
        wall += lamp * lit * hour(vec3(0.36), vec3(0.95), vec3(0.0)).x;
        c = mix(c, vec4(wall, 1.0), on);
    }
    return c;
}
vec3 above(vec2 p, float px, float soft, float glow) { // sky, clouds and sun at a point over the horizon
    float y = clamp(p.y / Horizon, 0.0, 1.0);
    vec3 c = sky(y);
    float d = length(p - Sun);
    c += hour(vec3(1.0, 0.42, 0.28) * 0.30, vec3(0.30, 0.45, 0.90) * 0.34, vec3(1.0, 0.85, 0.55) * 0.42) * exp(-hour(vec3(2.6), vec3(5.5), vec3(4.0)).x * max(d - SunR, 0.0));
    if (pc.night > 0.02 && soft == 0.0 && y < 0.8) { // stars
        vec2 g = p * 46.0, id = floor(g), o = vec2(hash(id), hash(id + 17.0)) * 0.7 + 0.15; float s = hash(id + 5.0);
        c += vec3(0.85, 0.92, 1.0) * step(0.62, s) * smoothstep(0.075, 0.0, length(fract(g) - o)) * (0.55 + 0.45 * sin(pc.time * (1.0 + 3.0 * s) + s * 50.0)) * (1.0 - y) * pc.night * 1.4;
    }
    float cloud = noise(vec2(p.x * 2.2 + pc.time * 0.012, p.y * 17.0)) * noise(vec2(p.x * 5.0 - pc.time * 0.02, p.y * 30.0));
    c = mix(c, c * 1.18 + vec3(0.06, 0.01, 0.03), smoothstep(0.30, 0.62, cloud) * smoothstep(0.2, 0.75, y) * 0.55);
    vec3 sun = mix(hour(vec3(1.0, 0.945, 0.67), vec3(0.95, 0.98, 1.0), vec3(1.0, 0.995, 0.90)), hour(vec3(1.0, 0.47, 0.42), vec3(0.66, 0.78, 0.98), vec3(1.0, 0.94, 0.70)), clamp((p.y - Sun.y) / SunR * 0.5 + 0.5, 0.0, 1.0));
    if (pc.night > 0.02) sun *= 1.0 - 0.13 * pc.night * smoothstep(0.45, 0.70, noise((p - Sun) * 26.0 + 3.0));
    c = mix(c, sun, smoothstep(px + soft, -px - soft, d - SunR) * glow);
    vec4 town = city(vec2(p.x, Horizon - p.y), px, c);
    return mix(c, town.rgb, town.a * (soft == 0.0 ? 1.0 : 0.75 * glow));
}
float segment(vec2 p, vec2 a, vec2 b, out float t) { vec2 d = b - a; t = clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0); return length(p - a - d * t); }
// One palm: base and height in p's units. Returns coverage. The crown moves with the wind; the fronds follow a little later.
float palm(vec2 p, vec2 base, float h, float lean, float seed, float px) {
    float wind = sin(pc.time * 0.55 + seed) * 0.6 + sin(pc.time * 1.27 + seed * 2.1) * 0.25 + noise(vec2(pc.time * 0.35, seed)) * 0.5;
    vec2 top = base + vec2(lean + wind * 0.022 * h, -h);
    if (abs(p.x - top.x) > h * 0.52 + abs(lean) || p.y < top.y - h * 0.50) return 0.0;
    float y = clamp((base.y - p.y) / h, 0.0, 1.0);
    float x = mix(base.x, top.x, y * y * 0.75 + y * 0.25);
    float w = mix(0.024, 0.0115, y) * h * (1.0 + 0.05 * sin(y * 95.0));
    float cover = (p.y > top.y ? smoothstep(px, -px, abs(p.x - x) - w) : 0.0);
    vec2 q = (p - top) / (h * 0.46);
    float e = px / (h * 0.46);
    if (dot(q, q) < 2.0) {
        cover = max(cover, smoothstep(e, -e, length(q) - 0.055));
        for (int i = 0; i < 9; ++i) {
            float k = float(i) / 8.0;
            float a = mix(-3.35, 0.21, k) + 0.07 * sin(float(i) * 12.9 + seed);
            float len = (0.80 + 0.20 * sin(float(i) * 4.7 + seed)) * (1.0 - 0.18 * exp(-18.0 * (k - 0.5) * (k - 0.5)));
            float flutter = wind * 0.06 + 0.035 * sin(pc.time * 1.9 + float(i) * 1.7 + seed);
            vec2 dir = vec2(cos(a), sin(a));
            vec2 tip = dir * len + vec2(flutter, 0.34 * abs(dir.x) + 0.04 + flutter * 0.4);
            // a bow: how far along the chord, and the arch above it there
            float chord = length(tip); vec2 u = tip / chord, v = vec2(-u.y, u.x);
            if (v.y < 0.0) v = -v;
            float along = dot(q, u) / chord;
            if (along < 0.0 || along > 1.0) continue;
            float arch = -0.62 * chord * along * (1.0 - along) * (0.35 + 0.65 * abs(dir.x));
            float side = dot(q, v) - arch, best = abs(side);
            if (best > 0.16) continue;
            float leaf = 0.135 * sin(3.14159 * min(1.0, along * 0.86 + 0.12)) * (0.45 + 0.55 * abs(fract(along * 8.0) * 2.0 - 1.0));
            float width = side > 0.0 ? leaf : 0.014;
            cover = max(cover, smoothstep(e, -e, best - width));
        }
    }
    return cover;
}
float helicopter(vec2 p, float px, out float lamp) {
    float way = mod(pc.time * 0.034 + 0.55, 2.4); vec2 q = p - vec2(1.05 - way, 0.135 + 0.012 * sin(pc.time * 0.5)); lamp = 0.0;
    if (abs(q.x) > 0.06 || abs(q.y) > 0.03) return 0.0;
    float t, e = length(q / vec2(1.0, 0.52)) - 0.0135; // it flies to the left: the nose there
    e = min(e, segment(q, vec2(0.006, -0.001), vec2(0.040, -0.004), t) - mix(0.0030, 0.0012, t));
    e = min(e, segment(q, vec2(0.040, -0.011), vec2(0.037, 0.001), t) - 0.0012);
    e = min(e, segment(q, vec2(0.0, -0.011), vec2(0.0, -0.005), t) - 0.0012);
    e = min(e, segment(q, vec2(-0.011, 0.011), vec2(0.012, 0.011), t) - 0.0008);
    float blade = 0.030 * (0.35 + 0.65 * abs(sin(pc.time * 23.0))); e = min(e, segment(q, vec2(-blade, -0.0115), vec2(blade, -0.0115), t) - 0.0007);
    lamp = exp(-length(q - vec2(0.002, 0.009)) * 330.0) * step(0.82, fract(pc.time * 0.9));
    return smoothstep(px, -px, e);
}
void main() {
    Sun = mix(mix(vec2(0.40, 0.455), vec2(0.43, 0.235), pc.night), vec2(0.45, 0.185), pc.day); SunR = hour(vec3(0.275), vec3(0.090), vec3(0.085)).x;
    float aspect = pc.size.x / pc.size.y, px = 1.0 / pc.size.y;
    vec2 p = vec2((uv.x - 0.5) * aspect, uv.y);
    float ink = palm(p, vec2(0.715, 1.03), 0.80, 0.045, 1.3, px);
    if (ink < 0.999) ink = max(ink, palm(p, vec2(0.205, 1.03), 0.42, -0.035, 4.1, px));
    float ground = 1.012 - 0.048 * exp(-pow((p.x - 0.64) / 0.42, 2.0)) - 0.010 * sin(p.x * 3.0);
    ink = max(ink, smoothstep(-px, px, p.y - ground));
    float panel = mix(0.86, 0.0, smoothstep(0.10, 0.60, uv.x + (uv.y - 0.5) * 0.10)) * pc.shade;
    if (ink > 0.999) { colour = vec4(Ink, 1.0); return; }
    vec3 c;
    if (p.y < Horizon) { c = above(p, px, 0.0, 1.0); float lamp, craft = helicopter(p, px, lamp); c = mix(c, Ink, craft); c += vec3(1.0, 0.12, 0.08) * lamp * 1.6; }
    else {
        // the sea: the sky mirrored at the horizon, bent by waves that shrink with distance
        float depth = (p.y - Horizon) / (1.0 - Horizon), z = 1.0 / (depth + 0.045);
        vec2 w = vec2(p.x * z * 1.6, z * 2.4);
        float swell = noise(w * vec2(0.9, 2.2) + vec2(pc.time * 0.22, pc.time * 0.75)) - 0.5;
        float ripple = noise(w * vec2(2.6, 6.5) + vec2(-pc.time * 0.35, pc.time * 1.5)) - 0.5;
        float tilt = swell * 0.65 + ripple * 0.35;
        vec2 m = vec2(p.x + tilt * (0.035 + depth * 0.16), Horizon - (p.y - Horizon) * 1.28 - abs(tilt) * 0.10 * depth);
        vec3 mirror = above(m, px * 3.0, depth * 0.12, 1.0 - smoothstep(0.05, 0.75, depth));
        vec3 deep = mix(hour(vec3(0.46, 0.15, 0.46), vec3(0.10, 0.045, 0.22), vec3(0.06, 0.52, 0.62)), hour(vec3(0.070, 0.045, 0.200), vec3(0.010, 0.012, 0.050), vec3(0.010, 0.20, 0.36)), smoothstep(0.0, 0.85, depth));
        c = mix(deep, mirror, mix(0.62, 0.20, smoothstep(0.0, 1.0, depth)));
        // the sun's path: glints on the waves that face it
        float path = exp(-pow((p.x - Sun.x) / (0.11 + depth * 0.26), 2.0));
        float glint = smoothstep(0.10, 0.34, tilt + 0.10 * sin(pc.time * 0.8 + w.y * 3.0));
        c += hour(vec3(1.0, 0.62, 0.36), vec3(0.45, 0.62, 0.95) * 0.8, vec3(1.0, 0.95, 0.78) * 0.8) * path * (glint * 0.85 + 0.07) * (1.0 - 0.45 * depth);
        c = mix(c, hour(vec3(1.0, 0.70, 0.48), vec3(0.75, 0.22, 0.55), vec3(0.85, 0.96, 0.92)), 0.55 * smoothstep(0.012, 0.0, depth));
    }
    c = mix(c, Ink, ink);
    c = mix(c, vec3(0.016, 0.010, 0.040), panel); // behind the text
    c += (hash(uv * pc.size) - 0.5) / 255.0; // dither: no bands in the sky
    colour = vec4(c, 1.0);
}
