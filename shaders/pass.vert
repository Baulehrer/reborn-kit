// Covers the viewport. (0,0) is the upper left corner.
out vec2 uv;      // in the picture
out vec2 screen;  // in the viewport
uniform vec4 cut;    // what is not shown of the picture: at the left and top, and altogether
uniform float flip;  // 1: into the window, whose rows run upwards
void main() {
    vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    screen = p;
    uv = cut.xy + p * (1.0 - cut.zw);
    float y = p.y * 2.0 - 1.0;
    gl_Position = vec4(p.x * 2.0 - 1.0, flip > 0.5 ? -y : y, 0.0, 1.0);
}
