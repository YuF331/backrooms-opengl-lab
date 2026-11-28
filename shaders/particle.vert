#version 330 core

layout (location = 0) in vec3 aBasePos;
layout (location = 1) in float aPhase;
layout (location = 2) in float aSize;
layout (location = 3) in float aBrightness;

uniform mat4 uView;
uniform mat4 uProjection;
uniform vec3 uViewPos;
uniform float uTime;

out float vAlpha;

void main() {
    // Slow organic floating drift in stale indoor air
    vec3 drift = vec3(
        sin(uTime * 0.35 + aPhase) * 0.22,
        cos(uTime * 0.28 + aPhase * 1.7) * 0.16,
        cos(uTime * 0.31 + aPhase * 0.8) * 0.22
    );
    vec3 worldPos = aBasePos + drift;
    vec4 viewPos = uView * vec4(worldPos, 1.0);
    float dist = max(length(uViewPos - worldPos), 0.5);

    gl_Position = uProjection * viewPos;
    gl_PointSize = clamp(aSize * (5.0 / dist), 1.5, 7.0);
    vAlpha = aBrightness * smoothstep(14.0, 2.0, dist) * smoothstep(0.4, 1.4, dist);
}
