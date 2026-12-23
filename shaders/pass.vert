// Covers the viewport. uv (0,0) is the upper left corner of the picture.
out vec2 uv;
uniform float flip;  // 1: into the window, whose rows run upwards
void main() {
    vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    uv = p;
    float y = p.y * 2.0 - 1.0;
    gl_Position = vec4(p.x * 2.0 - 1.0, flip > 0.5 ? -y : y, 0.0, 1.0);
}
