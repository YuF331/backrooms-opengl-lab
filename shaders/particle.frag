#version 330 core

in float vAlpha;
out vec4 FragColor;

uniform float uFogDensity;

void main() {
    vec2 c = gl_PointCoord - vec2(0.5);
    float r = length(c);
    if (r > 0.5) discard;
    float soft = pow(1.0 - r * 2.0, 2.2);
    vec3 dustCol = vec3(0.95, 0.92, 0.74);
    FragColor = vec4(dustCol, soft * vAlpha * 0.24);
}
