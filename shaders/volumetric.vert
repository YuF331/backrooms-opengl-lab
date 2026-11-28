#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec2 aUV;
layout (location = 3) in float aAlpha;
layout (location = 4) in float aPhase;

uniform mat4 uView;
uniform mat4 uProjection;
uniform vec3 uViewPos;
uniform float uTime;

out vec3 vColor;
out vec2 vUV;
out float vAlpha;
out float vDist;

void main() {
    vec4 worldPos = vec4(aPos, 1.0);
    vDist = length(uViewPos - aPos);

    float ballast = 1.0;
    if (aPhase > 0.0) {
        float slowWave = 0.5 + 0.5 * sin(uTime * 2.1 + aPhase);
        float microDip = 0.5 + 0.5 * sin(uTime * 7.3 + aPhase * 2.7);
        ballast = 0.55 + 0.30 * slowWave + 0.10 * microDip;
    }

    vColor = aColor;
    vUV = aUV;
    float nearFade = smoothstep(0.6, 2.2, vDist);
    float farFade  = smoothstep(22.0, 4.0, vDist);
    vAlpha = aAlpha * ballast * nearFade * farFade;

    gl_Position = uProjection * uView * worldPos;
}
