#version 330 core

in vec3 vColor;
in vec2 vUV;
in float vAlpha;
in float vDist;

out vec4 FragColor;

uniform float uFogDensity;

void main() {
    // Smooth horizontal edge feathering + vertical exponential fade eliminates any hard cone silhouette
    float edgeFeather = pow(sin(clamp(vUV.x, 0.0, 1.0) * 3.14159265), 1.9);
    float vertFade    = pow(1.0 - clamp(vUV.y, 0.0, 1.0), 1.85);
    float topSoft     = smoothstep(0.0, 0.08, vUV.y);
    float fog         = exp(-pow(vDist * uFogDensity * 0.85, 2.0));
    FragColor = vec4(vColor, vAlpha * edgeFeather * vertFade * topSoft * fog);
}
