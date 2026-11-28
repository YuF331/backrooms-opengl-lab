#version 330 core

out vec2 vUV;

void main() {
    // Fullscreen triangle generated purely from gl_VertexID (no vertex buffer required)
    vec2 pos = vec2(
        (gl_VertexID == 1) ? 3.0 : -1.0,
        (gl_VertexID == 2) ? 3.0 : -1.0
    );
    vUV = 0.5 * pos + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
