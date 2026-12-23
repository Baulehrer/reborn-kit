// Enlarges without uneven pixels: every pixel stays flat, only its border is one screen pixel soft.
// Reduces by averaging.
in vec2 uv;
out vec4 result;
uniform sampler2D source;
uniform vec2 sourceSize;
uniform vec2 targetSize;
void main() {
    vec2 scale = targetSize / sourceSize;
    if (min(scale.x, scale.y) >= 1.0) {
        vec2 p = uv * sourceSize;
        vec2 cell = floor(p);
        vec2 offset = fract(p) - 0.5;
        vec2 region = 0.5 - 0.5 / scale;
        vec2 inside = (offset - clamp(offset, -region, region)) * scale + 0.5;
        result = vec4(texture(source, (cell + inside) / sourceSize).rgb, 1.0);
        return;
    }
    vec3 sum = vec3(0.0);
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            sum += texture(source, uv + (vec2(float(x), float(y)) - 1.5) / 4.0 / targetSize).rgb;
        }
    }
    result = vec4(sum / 16.0, 1.0);
}
