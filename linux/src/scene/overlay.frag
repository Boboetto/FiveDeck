#version 450
// SPDX-License-Identifier: GPL-3.0-or-later
// The launcher's text over the scene, and the mark behind the chosen row: a dry brush stroke or a plain box.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;
layout(binding = 0) uniform sampler2D picture;
layout(push_constant) uniform Push { vec4 bar; vec4 tint; float slide; float alpha; } pc;
float hash(float n) { return fract(sin(n * 91.345) * 47453.5453); }
float noise(float n) { float i = floor(n), f = fract(n); return mix(hash(i), hash(i + 1.0), f * f * (3.0 - 2.0 * f)); }
float stroke(vec2 p, float brush) { // coverage; p in picture units
    vec2 q = p - pc.bar.xy;
    if (brush < 0.5) { vec2 d = min(q, pc.bar.zw - q); return clamp(d.x + 0.5, 0.0, 1.0) * clamp(d.y + 0.5, 0.0, 1.0); }
    q.x += (q.y - pc.bar.w * 0.5) * 0.22; // leans like the letters
    float top = 5.0 * noise(q.x * 0.011) + 3.0 * noise(q.x * 0.05), low = pc.bar.w - 6.0 * noise(q.x * 0.013 + 7.0) - 3.0 * noise(q.x * 0.06);
    float hair = noise(q.y * 0.23 + 3.0) * 0.7 + noise(q.y * 0.9) * 0.3; // each hair ends somewhere else
    float from = -12.0 - 20.0 * noise(q.y * 0.31 + 40.0), to = pc.bar.z + 10.0 + 85.0 * hair;
    float c = smoothstep(-1.2, 1.2, q.y - top) * smoothstep(-1.2, 1.2, low - q.y) * smoothstep(-1.5, 1.5, q.x - from) * smoothstep(-3.0, 3.0, to - q.x);
    float dry = smoothstep(pc.bar.z * 0.80, pc.bar.z + 60.0, q.x); // the paint runs out
    return c * (1.0 - dry * smoothstep(0.45, 0.75, noise(q.y * 0.55 + 11.0) * 0.8 + 0.2 * noise(q.x * 0.05 + q.y)));
}
void main() {
    vec2 p = uv * vec2(1920.0, 1080.0);
    vec4 words = texture(picture, uv - vec2(pc.slide, 0.0)) * pc.alpha;
    if (uv.x < pc.slide) words = vec4(0.0);
    vec4 under = vec4(0.0);
    if (pc.bar.z > 1.0 && p.y > pc.bar.y - 10.0 && p.y < pc.bar.y + pc.bar.w + 24.0 && p.x < pc.bar.x + pc.bar.z + 180.0) {
        vec2 at = p - vec2(pc.slide * 1920.0, 0.0);
        float body = stroke(at, pc.tint.a), shadow = pc.tint.a > 0.5 ? stroke(at - vec2(9.0, 10.0), pc.tint.a) * 0.75 : 0.0;
        under = vec4(pc.tint.rgb * body, body); under += vec4(0.0, 0.0, 0.0, shadow) * (1.0 - body); under *= pc.alpha;
    }
    colour = words + under * (1.0 - words.a);
}
