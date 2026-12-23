// After the public domain CRT styled scan-line shader by Timothy Lottes: curved glass, shadow mask, soft beam.
in vec2 screen;
out vec4 result;
uniform sampler2D source;
uniform vec2 sourceSize;
uniform vec2 targetSize;
uniform vec4 cut;

const float kHardScan = -8.0;
const float kHardPix = -3.0;
const vec2 kWarp = vec2(0.035, 0.031);
const float kMaskDark = 0.5;
const float kMaskLight = 1.5;

vec3 linearAt(vec2 cell) {
    vec2 p = (cell + 0.5) / sourceSize;
    if (any(lessThan(p, vec2(0.0))) || any(greaterThan(p, vec2(1.0)))) {
        return vec3(0.0);
    }
    vec3 c = texture(source, p).rgb;
    return c * c;
}

float gauss(float distance, float scale) { return exp2(scale * distance * distance); }

vec3 row(vec2 cell, float x, float line, int reach) {
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = -reach; i <= reach; ++i) {
        float w = gauss(x + float(i), kHardPix);
        sum += linearAt(cell + vec2(float(i), line)) * w;
        total += w;
    }
    return sum / total;
}

vec3 mask(vec2 p) {
    float line = kMaskLight;
    float odd = fract(p.x / 6.0) < 0.5 ? 1.0 : 0.0;
    if (fract((p.y + odd) / 2.0) < 0.5) {
        line = kMaskDark;
    }
    float x = fract(p.x / 3.0);
    vec3 m = x < 0.333 ? vec3(kMaskLight, kMaskDark, kMaskDark)
           : x < 0.666 ? vec3(kMaskDark, kMaskLight, kMaskDark) : vec3(kMaskDark, kMaskDark, kMaskLight);
    return m * line;
}

void main() {
    vec2 bent = screen * 2.0 - 1.0;
    bent *= 1.0 + bent.yx * bent.yx * kWarp;
    bent = bent * 0.5 + 0.5;
    if (any(lessThan(bent, vec2(0.0))) || any(greaterThan(bent, vec2(1.0)))) {
        result = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    vec2 p = (cut.xy + bent * (1.0 - cut.zw)) * sourceSize;
    vec2 cell = floor(p);
    vec2 d = 0.5 - fract(p);
    float visible = smoothstep(1.5, 3.0, targetSize.y / sourceSize.y);  // as for the other tube
    float wa = gauss(d.y - 1.0, kHardScan), wb = gauss(d.y, kHardScan), wc = gauss(d.y + 1.0, kHardScan);
    vec3 a = row(cell, d.x, -1.0, 1), b = row(cell, d.x, 0.0, 2), c = row(cell, d.x, 1.0, 1);
    vec3 lines = a * wa + b * wb + c * wc;
    vec3 colour = pow(max(lines, 0.0), vec3(1.2)) * mask(gl_FragCoord.xy);
    colour = pow(colour, vec3(1.0 / 2.4)) * 1.16;
    vec3 plain = sqrt((a * wa + b * wb + c * wc) / (wa + wb + wc));
    result = vec4(clamp(mix(plain, colour, visible), 0.0, 1.0), 1.0);
}
