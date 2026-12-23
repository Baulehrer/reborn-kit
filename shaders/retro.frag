// Hyllian's CRT Shader, adapted to GLSL 3.30.
//
// Copyright (C) 2011-2016 Hyllian - sergiogdb@gmail.com
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
in vec2 uv;
out vec4 result;
uniform sampler2D source;
uniform vec2 sourceSize;
uniform vec2 targetSize;

const float kScanlines = 0.50;
const float kBeamMin = 0.86;
const float kBeamMax = 1.0;
const float kAntiRinging = 0.8;
const float kBoost = 1.5;

vec3 linearAt(vec2 p) { return pow(texture(source, p).rgb, vec3(2.5)); }

// Horizontal Catmull-Rom weights.
vec4 weights(float x) {
    float x2 = x * x;
    float x3 = x2 * x;
    return vec4(-0.5 * x3 + x2 - 0.5 * x, 1.5 * x3 - 2.5 * x2 + 1.0, -1.5 * x3 + 2.0 * x2 + 0.5 * x, 0.5 * x3 - 0.5 * x2);
}

void main() {
    vec2 dx = vec2(1.0 / sourceSize.x, 0.0);
    vec2 dy = vec2(0.0, 1.0 / sourceSize.y);
    vec2 p = uv * sourceSize + vec2(-0.5, 0.5);
    vec2 tc = (floor(p) + 0.5) / sourceSize;
    vec2 fp = fract(p);
    vec3 c00 = linearAt(tc - dx - dy), c01 = linearAt(tc - dy), c02 = linearAt(tc + dx - dy), c03 = linearAt(tc + 2.0 * dx - dy);
    vec3 c10 = linearAt(tc - dx), c11 = linearAt(tc), c12 = linearAt(tc + dx), c13 = linearAt(tc + 2.0 * dx);
    vec3 low = min(min(c01, c11), min(c02, c12));
    vec3 high = max(max(c01, c11), max(c02, c12));
    vec4 w = weights(fp.x);
    vec3 upper = c00 * w.x + c01 * w.y + c02 * w.z + c03 * w.w;
    vec3 lower = c10 * w.x + c11 * w.y + c12 * w.z + c13 * w.w;
    upper = mix(upper, clamp(upper, low, high), kAntiRinging);
    lower = mix(lower, clamp(lower, low, high), kAntiRinging);
    upper = max(upper, 0.0);
    lower = max(lower, 0.0);

    // Dark lines need about three rows of the screen; below that they would turn into a coarse pattern.
    float rows = targetSize.y / sourceSize.y;
    float strength = 10.0 * kScanlines * smoothstep(1.5, 3.0, rows);
    vec3 d0 = clamp(fp.y / (mix(vec3(kBeamMin), vec3(kBeamMax), upper) + 0.0000001), 0.0, 1.0);
    vec3 d1 = clamp((1.0 - fp.y) / (mix(vec3(kBeamMin), vec3(kBeamMax), lower) + 0.0000001), 0.0, 1.0);
    d0 = exp(-strength * d0 * d0);
    d1 = exp(-strength * d1 * d1);
    vec3 flatColour = mix(upper, lower, smoothstep(0.35, 0.65, fp.y));
    vec3 colour = mix(flatColour / kBoost, clamp(upper * d0 + lower * d1, 0.0, 1.0), smoothstep(1.5, 3.0, rows));
    colour *= kBoost;
    vec3 mask = mod(floor(gl_FragCoord.x), 2.0) < 1.0 ? vec3(1.0, 0.7, 1.0) : vec3(0.7, 1.0, 0.7);
    colour *= mix(vec3(1.0), mask, smoothstep(1.5, 3.0, rows));
    result = vec4(pow(clamp(colour, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
