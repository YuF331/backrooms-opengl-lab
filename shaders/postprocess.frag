#version 330 core

in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform float uTime;
uniform vec2 uResolution;

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 centered = vUV - 0.5;
    float r2 = dot(centered, centered);

    // Ultra-subtle edge chromatic aberration (found-footage camcorder lens feel, never distracting)
    vec2 caOffset = centered * r2 * 0.0045;
    float r = texture(uSceneTex, clamp(vUV + caOffset, 0.001, 0.999)).r;
    float g = texture(uSceneTex, vUV).g;
    float b = texture(uSceneTex, clamp(vUV - caOffset, 0.001, 0.999)).b;
    vec3 col = vec3(r, g, b);

    // ACES filmic tone mapping + slight exposure lift for crisp low-light legibility
    col = acesToneMap(col * 1.18);

    // Subtle liminal warm-olive color grading
    col = pow(col, vec3(1.0 / 2.2));
    col *= vec3(1.01, 1.00, 0.95);

    // Soft peripheral vignette (psychological enclosure without hurting center readability)
    float vignette = smoothstep(0.92, 0.24, r2);
    col *= mix(0.68, 1.0, vignette);

    // Subtle high-frequency analog film grain (strictly low-amplitude, zero flashing)
    float grain = (hash12(gl_FragCoord.xy + fract(uTime * 17.3) * 100.0) - 0.5) * 0.024;
    col = clamp(col + vec3(grain), 0.0, 1.0);

    FragColor = vec4(col, 1.0);
}
