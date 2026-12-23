in vec2 uv;
in vec4 tint;
out vec4 result;
uniform sampler2D source;
uniform int letters;
void main() {
    vec4 c = texture(source, uv);
    result = letters == 1 ? vec4(tint.rgb, tint.a * c.r) : c * tint;
}
