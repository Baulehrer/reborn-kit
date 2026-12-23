// Step 0 keeps bright places, step 1 keeps everything; both reduce. Step 2 is one direction of a blur.
in vec2 uv;
out vec4 result;
uniform sampler2D source;
uniform vec2 delta;
uniform int step_;
void main() {
    if (step_ < 2) {
        vec3 c = vec3(0.0);
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 2; ++x) {
                c += texture(source, uv + (vec2(float(x), float(y)) - 0.5) * delta).rgb * 0.25;
            }
        }
        float l = max(max(c.r, c.g), c.b);
        result = vec4(step_ == 0 ? c * smoothstep(0.38, 0.95, l) : c, 1.0);
        return;
    }
    vec3 c = texture(source, uv).rgb * 0.227027;
    c += (texture(source, uv + delta * 1.384615).rgb + texture(source, uv - delta * 1.384615).rgb) * 0.316216;
    c += (texture(source, uv + delta * 3.230769).rgb + texture(source, uv - delta * 3.230769).rgb) * 0.070270;
    result = vec4(c, 1.0);
}
