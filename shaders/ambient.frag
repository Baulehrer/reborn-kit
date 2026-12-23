// The sides of a wide window: the blurred picture, dark, in the colours of the theme.
in vec2 uv;
out vec4 result;
uniform sampler2D source;
uniform vec4 tint;
uniform float amount;  // of the picture
void main() {
    vec3 c = texture(source, uv).rgb * amount;
    float edge = abs(uv.x * 2.0 - 1.0);
    result = vec4(mix(c, tint.rgb, 0.45) * (1.0 - 0.45 * edge * edge), 1.0);
}
