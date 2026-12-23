layout(location = 0) in vec2 position;
layout(location = 1) in vec2 corner;
layout(location = 2) in vec4 colour;
out vec2 uv;
out vec4 tint;
uniform vec2 size;
void main() {
    uv = corner;
    tint = colour;
    gl_Position = vec4(position.x / size.x * 2.0 - 1.0, 1.0 - position.y / size.y * 2.0, 0.0, 1.0);
}
