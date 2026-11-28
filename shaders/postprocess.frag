#version 330 core

in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform float uTime;
uniform vec2 uResolution;
uniform bool uVHSMode;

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

// NTSC YIQ color space conversions for authentic subtle VHS chrominance smear
vec3 rgb2yiq(vec3 c) {
    return vec3(
        0.299 * c.r + 0.587 * c.g + 0.114 * c.b,
        0.596 * c.r - 0.274 * c.g - 0.322 * c.b,
        0.211 * c.r - 0.523 * c.g + 0.312 * c.b
    );
}

vec3 yiq2rgb(vec3 yiq) {
    return vec3(
        yiq.x + 0.956 * yiq.y + 0.621 * yiq.z,
        yiq.x - 0.272 * yiq.y - 0.647 * yiq.z,
        yiq.x - 1.106 * yiq.y + 1.703 * yiq.z
    );
}

// ---- Procedural 7-Segment & Glyph SDF for Vintage Camcorder OSD (zero font textures) ----
float sdBox(vec2 p, vec2 b) {
    vec2 q = abs(p) - b;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
}

// 7-segment bitmask: bits 0..6 = top, topRight, botRight, bottom, botLeft, topLeft, mid
float sdDigit(vec2 p, int digit) {
    const int masks[10] = int[10](
        0x3F, // 0
        0x06, // 1
        0x5B, // 2
        0x4F, // 3
        0x66, // 4
        0x6D, // 5
        0x7D, // 6
        0x07, // 7
        0x7F, // 8
        0x6F  // 9
    );
    int m = masks[clamp(digit, 0, 9)];
    float d = 1e5;
    float w = 0.24, t = 0.065;
    if ((m & 1)  != 0) d = min(d, sdBox(p - vec2(0.0,  0.42), vec2(w, t)));
    if ((m & 2)  != 0) d = min(d, sdBox(p - vec2(w,    0.21), vec2(t, 0.21)));
    if ((m & 4)  != 0) d = min(d, sdBox(p - vec2(w,   -0.21), vec2(t, 0.21)));
    if ((m & 8)  != 0) d = min(d, sdBox(p - vec2(0.0, -0.42), vec2(w, t)));
    if ((m & 16) != 0) d = min(d, sdBox(p - vec2(-w,  -0.21), vec2(t, 0.21)));
    if ((m & 32) != 0) d = min(d, sdBox(p - vec2(-w,   0.21), vec2(t, 0.21)));
    if ((m & 64) != 0) d = min(d, sdBox(p - vec2(0.0,  0.00), vec2(w, t)));
    return d;
}

float sdColon(vec2 p) {
    float d1 = length(p - vec2(0.0,  0.18)) - 0.07;
    float d2 = length(p - vec2(0.0, -0.18)) - 0.07;
    return min(d1, d2);
}

float sdCharR(vec2 p) {
    float d = sdBox(p - vec2(-0.22, 0.0), vec2(0.065, 0.44));
    d = min(d, sdBox(p - vec2(0.0,  0.38), vec2(0.24, 0.065)));
    d = min(d, sdBox(p - vec2(0.0,  0.02), vec2(0.24, 0.065)));
    d = min(d, sdBox(p - vec2(0.22, 0.20), vec2(0.065, 0.20)));
    vec2 pa = p - vec2(0.02, 0.02), ba = vec2(0.22, -0.44);
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    d = min(d, length(pa - ba * h) - 0.065);
    return d;
}

float sdCharE(vec2 p) {
    float d = sdBox(p - vec2(-0.22, 0.0), vec2(0.065, 0.44));
    d = min(d, sdBox(p - vec2(0.02,  0.38), vec2(0.24, 0.065)));
    d = min(d, sdBox(p - vec2(-0.02, 0.00), vec2(0.20, 0.065)));
    d = min(d, sdBox(p - vec2(0.02, -0.38), vec2(0.24, 0.065)));
    return d;
}

float sdCharC(vec2 p) {
    float d = sdBox(p - vec2(-0.22, 0.0), vec2(0.065, 0.44));
    d = min(d, sdBox(p - vec2(0.02,  0.38), vec2(0.24, 0.065)));
    d = min(d, sdBox(p - vec2(0.02, -0.38), vec2(0.24, 0.065)));
    return d;
}

void main() {
    vec2 uv = vUV;
    vec2 centered = uv - 0.5;
    float r2 = dot(centered, centered);

    // Subtle camcorder optical barrel curve + gentle slow tape tracking wave (VHS mode)
    if (uVHSMode) {
        uv = 0.5 + centered * (1.0 + 0.028 * r2);
        // Ultra-subtle slow rolling tracking line (no harsh flashing spikes!)
        float bandY = fract(uTime * 0.075);
        float band = 1.0 / (1.0 + 180.0 * pow(uv.y - bandY, 2.0));
        uv.x += sin(uv.y * 90.0 + uTime * 3.0) * 0.0014 * band;
    }

    vec2 texel = 1.0 / max(uResolution, vec2(1.0));
    vec2 clampedUV = clamp(uv, vec2(0.002), vec2(0.998));

    // Sample HDR scene with subtle YIQ chrominance horizontal smear (authentic 90s VHS color bleed)
    vec3 hdrCol;
    if (uVHSMode) {
        vec3 baseYIQ = rgb2yiq(texture(uSceneTex, clampedUV).rgb);
        vec2 iqAccum = baseYIQ.yz * 0.36;
        iqAccum += rgb2yiq(texture(uSceneTex, clamp(clampedUV + vec2( 2.0 * texel.x, 0.0), 0.002, 0.998)).rgb).yz * 0.22;
        iqAccum += rgb2yiq(texture(uSceneTex, clamp(clampedUV + vec2(-2.0 * texel.x, 0.0), 0.002, 0.998)).rgb).yz * 0.22;
        iqAccum += rgb2yiq(texture(uSceneTex, clamp(clampedUV + vec2( 4.5 * texel.x, 0.0), 0.002, 0.998)).rgb).yz * 0.10;
        iqAccum += rgb2yiq(texture(uSceneTex, clamp(clampedUV + vec2(-4.5 * texel.x, 0.0), 0.002, 0.998)).rgb).yz * 0.10;
        hdrCol = max(yiq2rgb(vec3(baseYIQ.x, iqAccum)), vec3(0.0));
    } else {
        vec2 caOffset = centered * r2 * 0.004;
        hdrCol = vec3(
            texture(uSceneTex, clamp(clampedUV + caOffset, 0.002, 0.998)).r,
            texture(uSceneTex, clampedUV).g,
            texture(uSceneTex, clamp(clampedUV - caOffset, 0.002, 0.998)).b
        );
    }

    // Soft HDR Bloom Halo around emissive fluorescent troffers & glowing EXIT signs (pixels > 1.05)
    vec3 bloom = vec3(0.0);
    const vec2 offsets[8] = vec2[8](
        vec2( 1.0,  0.0), vec2(-1.0,  0.0), vec2( 0.0,  1.0), vec2( 0.0, -1.0),
        vec2( 0.7,  0.7), vec2(-0.7,  0.7), vec2( 0.7, -0.7), vec2(-0.7, -0.7)
    );
    for (int i = 0; i < 8; ++i) {
        vec3 s1 = texture(uSceneTex, clamp(clampedUV + offsets[i] * texel * 5.0, 0.002, 0.998)).rgb;
        vec3 s2 = texture(uSceneTex, clamp(clampedUV + offsets[i] * texel * 12.0, 0.002, 0.998)).rgb;
        bloom += max(s1 - vec3(1.02), vec3(0.0)) * 0.055;
        bloom += max(s2 - vec3(1.02), vec3(0.0)) * 0.032;
    }
    hdrCol += bloom;

    // ACES filmic tone mapping + slight exposure lift
    vec3 col = acesToneMap(hdrCol * 1.18);
    col = pow(col, vec3(1.0 / 2.2));
    // Slight off-white-balance warm-olive tint (classic found-footage Backrooms)
    col *= vec3(1.01, 1.00, 0.94);

    // Subtle horizontal VHS scanlines (very low amplitude so visibility stays sharp)
    if (uVHSMode) {
        float scan = 0.975 + 0.025 * sin(gl_FragCoord.y * 1.5708);
        col *= scan;
    }

    // Soft peripheral vignette
    float vignette = smoothstep(0.95, 0.24, r2);
    col *= mix(0.66, 1.0, vignette);

    // Fine analog film grain (strictly low-amplitude, zero flashing)
    float grainAmp = uVHSMode ? 0.030 : 0.020;
    float grain = (hash12(gl_FragCoord.xy + fract(uTime * 17.3) * 100.0) - 0.5) * grainAmp;
    col = clamp(col + vec3(grain), 0.0, 1.0);

    // ---- Vintage Camcorder Minimal OSD (top-left REC + bottom-left Timecode, 100% procedural SDF) ----
    if (uVHSMode) {
        vec2 px = gl_FragCoord.xy;
        float h = uResolution.y;

        // Top-left: "● REC"
        vec2 recBase = vec2(34.0, h - 34.0);
        float scale = 15.0;
        vec2 rp = (px - recBase) / scale;
        float dotD = length(rp) - 0.36;
        float rD = sdCharR(rp - vec2(1.05, 0.0));
        float eD = sdCharE(rp - vec2(1.85, 0.0));
        float cD = sdCharC(rp - vec2(2.65, 0.0));
        float recText = smoothstep(0.08, -0.02, min(rD, min(eD, cD)));
        float recDot  = smoothstep(0.08, -0.02, dotD);
        // Gentle slow breathing pulse on the tiny REC indicator dot (strictly no strobe!)
        float pulse = 0.65 + 0.35 * sin(uTime * 2.2);
        col = mix(col, vec3(0.92, 0.16, 0.14), recDot * 0.85 * pulse);
        col = mix(col, vec3(0.92, 0.91, 0.86), recText * 0.78);

        // Bottom-left: live camcorder timecode "00:MM:SS"
        int totalSec = int(floor(uTime));
        int mins = (totalSec / 60) % 60;
        int secs = totalSec % 60;
        int d0 = 0, d1 = 0;
        int d2 = mins / 10, d3 = mins % 10;
        int d4 = secs / 10, d5 = secs % 10;

        vec2 tcBase = vec2(32.0, 30.0);
        vec2 tp = (px - tcBase) / 14.0;
        float tc = 1e5;
        tc = min(tc, sdDigit(tp - vec2(0.0, 0.0), d0));
        tc = min(tc, sdDigit(tp - vec2(0.85, 0.0), d1));
        tc = min(tc, sdColon(tp - vec2(1.50, 0.0)));
        tc = min(tc, sdDigit(tp - vec2(2.15, 0.0), d2));
        tc = min(tc, sdDigit(tp - vec2(3.00, 0.0), d3));
        tc = min(tc, sdColon(tp - vec2(3.65, 0.0)));
        tc = min(tc, sdDigit(tp - vec2(4.30, 0.0), d4));
        tc = min(tc, sdDigit(tp - vec2(5.15, 0.0), d5));
        float tcMask = smoothstep(0.08, -0.02, tc);
        col = mix(col, vec3(0.90, 0.90, 0.84), tcMask * 0.72);
    }

    FragColor = vec4(col, 1.0);
}
