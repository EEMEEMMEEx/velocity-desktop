#version 300 es
precision highp float;
// Down-sample to half the size: 13 taps (each a bilinear 2x2 average) over 6x6 source texels,
// weighted like a small Gaussian, so fine lines and text don't alias into bands that crawl as
// things move. (The dual-Kawase 5 taps at half a texel all land on texel centres: a 2x2 box.)
in vec2 vUV;
uniform sampler2D uTex;
uniform vec2  uHalfPixel;   // 0.5 / source size
uniform float uOffset;      // spread, in source texels (1)
out vec4 frag;
vec4 at(vec2 t, float x, float y) { return texture(uTex, vUV + t * vec2(x, y)); }
void main() {
    vec2 t = uHalfPixel * 2.0 * uOffset;
    vec4 s = at(t, 0.0, 0.0) * 0.125;
    s += (at(t, -1.0, -1.0) + at(t, 1.0, -1.0) + at(t, -1.0, 1.0) + at(t, 1.0, 1.0)) * 0.125;
    s += (at(t, 0.0, -2.0) + at(t, -2.0, 0.0) + at(t, 2.0, 0.0) + at(t, 0.0, 2.0)) * 0.0625;
    s += (at(t, -2.0, -2.0) + at(t, 2.0, -2.0) + at(t, -2.0, 2.0) + at(t, 2.0, 2.0)) * 0.03125;
    frag = s;
}
