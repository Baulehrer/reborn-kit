// Puts the processed picture together: coarse and fine lines, and the light of bright places.
in vec2 uv;
in vec2 screen;
out vec4 result;
uniform sampler2D coarse;
uniform sampler2D fine;
uniform sampler2D lines;  // 1 for lines in high resolution
uniform sampler2D light;
uniform float glow;
void main() {
    vec3 colour = mix(texture(coarse, screen).rgb, texture(fine, screen).rgb, step(0.5, texture(lines, vec2(0.5, uv.y)).r));
    if (glow > 0.0) {
        // Light adds up linearly; in the space of the picture it would wash out the highlights.
        vec3 halo = texture(light, uv).rgb;
        colour = pow(pow(colour, vec3(2.2)) + pow(halo, vec3(2.2)) * glow * 1.8, vec3(1.0 / 2.2));
    }
    result = vec4(clamp(colour, 0.0, 1.0), 1.0);
}
