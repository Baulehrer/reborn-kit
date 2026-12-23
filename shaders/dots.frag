// A display of lamps, as on a pinball machine: every pixel of the source is a round, glowing dot.
in vec2 uv;
out vec4 result;
uniform sampler2D source;  // smooth between its pixels
uniform vec2 sourceSize;
uniform vec2 targetSize;
void main() {
    vec2 place = uv * sourceSize;
    vec2 middle = (floor(place) + 0.5) / sourceSize;
    vec3 lamp = texture(source, middle).rgb;
    float size = targetSize.x / sourceSize.x;  // of a dot, in pixels of the window
    float away = length(fract(place) - 0.5);
    float soft = clamp(1.0 / size, 0.02, 0.5);
    float dot_ = 1.0 - smoothstep(0.43 - soft, 0.43 + soft, away);
    // Bright in the middle, and with a faint body when it is dark.
    vec3 lit = lamp * (0.82 + 0.35 * (1.0 - smoothstep(0.0, 0.45, away)));
    vec3 body = vec3(0.045, 0.040, 0.042) + lamp * 0.1;
    vec3 colour = mix(vec3(0.012), max(lit, body), dot_);
    // The light around lit dots.
    colour += texture(source, uv).rgb * 0.16;
    // Too small for dots: just the picture.
    colour = mix(lamp, colour, smoothstep(2.0, 3.5, size));
    result = vec4(min(colour, 1.0), 1.0);
}
