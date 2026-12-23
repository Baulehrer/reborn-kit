// Catmull-Rom enlargement in nine samples, limited to the colours around; averages when reducing.
in vec2 uv;
out vec4 result;
uniform sampler2D source;
uniform vec2 sourceSize;
uniform vec2 targetSize;
uniform vec2 shift;  // the smoothing filter moves the picture; this puts it back
void main() {
    vec2 here = uv - shift;
    if (min(targetSize.x / sourceSize.x, targetSize.y / sourceSize.y) < 1.0) {
        vec3 sum = vec3(0.0);
        for (int y = 0; y < 3; ++y) {
            for (int x = 0; x < 3; ++x) {
                sum += texture(source, here + (vec2(float(x), float(y)) - 1.0) / 3.0 / targetSize).rgb;
            }
        }
        result = vec4(sum / 9.0, 1.0);
        return;
    }
    vec2 p = here * sourceSize;
    vec2 centre = floor(p - 0.5) + 0.5;
    vec2 f = p - centre;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 t0 = (centre - 1.0) / sourceSize;
    vec2 t3 = (centre + 2.0) / sourceSize;
    vec2 t12 = (centre + w2 / w12) / sourceSize;
    vec3 sum = texture(source, vec2(t0.x, t0.y)).rgb * w0.x * w0.y + texture(source, vec2(t12.x, t0.y)).rgb * w12.x * w0.y +
               texture(source, vec2(t3.x, t0.y)).rgb * w3.x * w0.y + texture(source, vec2(t0.x, t12.y)).rgb * w0.x * w12.y +
               texture(source, vec2(t12.x, t12.y)).rgb * w12.x * w12.y + texture(source, vec2(t3.x, t12.y)).rgb * w3.x * w12.y +
               texture(source, vec2(t0.x, t3.y)).rgb * w0.x * w3.y + texture(source, vec2(t12.x, t3.y)).rgb * w12.x * w3.y +
               texture(source, vec2(t3.x, t3.y)).rgb * w3.x * w3.y;
    result = vec4(clamp(sum, 0.0, 1.0), 1.0);
}
