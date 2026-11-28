#version 330 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vMatId;
in float vAux;

out vec4 FragColor;

const int MAX_LIGHTS = 24;

uniform vec3 uViewPos;
uniform vec3 uViewFront;
uniform float uTime;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform bool uFlashlightOn;

uniform int uLightCount;
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightColor[MAX_LIGHTS];
uniform float uLightIntensity[MAX_LIGHTS];
uniform int uLightType[MAX_LIGHTS];

// ---- Procedural Hash & Value Noise (100% algorithmic, zero external textures) ----
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float amp = 0.5;
    mat2 rot = mat2(0.80, -0.60, 0.60, 0.80);
    for (int i = 0; i < 4; ++i) {
        v += amp * valueNoise(p);
        p = rot * p * 2.04 + vec2(17.1, 31.7);
        amp *= 0.5;
    }
    return v;
}

float sdBox2D(vec2 p, vec2 b) {
    vec2 q = abs(p) - b;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
}

float sdSegment2D(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h);
}

// Procedural SDF glyphs for glowing EXIT sign (no font or image files)
float sdLetterE(vec2 p) {
    float d = sdBox2D(p - vec2(-0.07, 0.0), vec2(0.022, 0.14));
    d = min(d, sdBox2D(p - vec2(0.0,  0.118), vec2(0.085, 0.022)));
    d = min(d, sdBox2D(p - vec2(-0.01, 0.0),  vec2(0.072, 0.020)));
    d = min(d, sdBox2D(p - vec2(0.0, -0.118), vec2(0.085, 0.022)));
    return d;
}

float sdLetterX(vec2 p) {
    float d1 = sdSegment2D(p, vec2(-0.075, -0.125), vec2(0.075, 0.125)) - 0.022;
    float d2 = sdSegment2D(p, vec2(-0.075,  0.125), vec2(0.075, -0.125)) - 0.022;
    return min(d1, d2);
}

float sdLetterI(vec2 p) {
    float d = sdBox2D(p, vec2(0.024, 0.14));
    d = min(d, sdBox2D(p - vec2(0.0,  0.122), vec2(0.06, 0.018)));
    d = min(d, sdBox2D(p - vec2(0.0, -0.122), vec2(0.06, 0.018)));
    return d;
}

float sdLetterT(vec2 p) {
    float d = sdBox2D(p - vec2(0.0, -0.01), vec2(0.024, 0.13));
    d = min(d, sdBox2D(p - vec2(0.0,  0.118), vec2(0.092, 0.022)));
    return d;
}

float sdArrowLeft(vec2 p) {
    float shaft = sdBox2D(p - vec2(0.02, 0.0), vec2(0.11, 0.022));
    float h1 = sdSegment2D(p, vec2(-0.10, 0.0), vec2(-0.01, 0.09)) - 0.020;
    float h2 = sdSegment2D(p, vec2(-0.10, 0.0), vec2(-0.01, -0.09)) - 0.020;
    return min(shaft, min(h1, h2));
}

void main() {
    int matId = int(floor(vMatId + 0.5));
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);

    vec3 albedo = vec3(0.75, 0.70, 0.45);
    vec3 emissive = vec3(0.0);
    float roughness = 0.85;
    float specStrength = 0.08;
    float ao = 1.0;

    // ---- 1. Procedural Surface Generation ----
    if (matId == 0) {
        // MAT_WALLPAPER: Damp Backrooms Level 0 yellow striped & arrow-damask wallpaper
        vec2 uv = vUV;
        float stripe = 0.5 + 0.5 * sin(uv.x * 26.0);
        // Classic repeating diamond/chevron motif
        vec2 cell = fract(uv * vec2(2.6, 2.2)) - 0.5;
        float chevron = smoothstep(0.05, 0.01, abs(abs(cell.x) + abs(cell.y) - 0.24));
        float innerDot = smoothstep(0.08, 0.03, length(cell));
        float motif = max(chevron * 0.55, innerDot * 0.35);

        // Subtle wallpaper seam lines every 0.9m
        float seam = smoothstep(0.012, 0.0, abs(fract(uv.x * 1.11) - 0.5));

        // Organic damp stains & rising moisture near floor
        float grime = fbm(vWorldPos.xz * 0.9 + vec2(vWorldPos.y * 1.3, 4.2));
        float lowDamp = smoothstep(0.95, 0.0, uv.y) * (0.45 + 0.55 * grime);
        float topCrease = smoothstep(2.65, 3.1, uv.y);

        vec3 baseYellow = vec3(0.76, 0.69, 0.39);
        vec3 stripeYellow = vec3(0.64, 0.57, 0.29);
        albedo = mix(baseYellow, stripeYellow, stripe * 0.48 + motif * 0.42);

        // Damp olive-brown water stains (stronger on sunken level where vAux > 0.5)
        float dampFactor = mix(0.26, 0.56, step(0.5, vAux));
        vec3 dampTint = vec3(0.42, 0.40, 0.23);
        albedo = mix(albedo, dampTint, clamp(lowDamp * dampFactor + max(grime - 0.58, 0.0) * dampFactor * 1.3, 0.0, 0.72));
        albedo *= (1.0 - seam * 0.14);

        // Paper micro-grain bump
        float micro = valueNoise(uv * 48.0) - 0.5;
        albedo *= (0.96 + 0.08 * micro);

        // Architectural corner AO near floor & ceiling
        ao = 1.0 - lowDamp * 0.22 - topCrease * 0.20;
        roughness = mix(0.88, 0.55, lowDamp * 0.5);
        specStrength = 0.07;

        // Subtle normal perturbation from wallpaper stripes & moisture
        N = normalize(N + vec3(micro * 0.05, (stripe - 0.5) * 0.025, micro * 0.05));
    }
    else if (matId == 1) {
        // MAT_CARPET: Damp mottled beige office carpet + reflective water puddles
        vec2 p = vWorldPos.xz;
        float fiber = valueNoise(p * 34.0) * 0.55 + valueNoise(p * 82.0) * 0.45;
        float stain = fbm(p * 0.75 + vec2(3.1, 7.4));
        float tileSeam = max(
            smoothstep(0.015, 0.0, abs(fract(p.x / 1.8) - 0.5)),
            smoothstep(0.015, 0.0, abs(fract(p.y / 1.8) - 0.5))
        );

        vec3 dryCarpet = vec3(0.49, 0.44, 0.28);
        vec3 stainedCarpet = vec3(0.32, 0.29, 0.18);
        albedo = mix(dryCarpet, stainedCarpet, smoothstep(0.38, 0.76, stain));
        albedo *= (0.88 + 0.24 * fiber) * (1.0 - tileSeam * 0.09);

        roughness = 0.94;
        specStrength = 0.04;

        // Procedural wet water puddles (vAux > 0.75)
        if (vAux > 0.75) {
            float puddleNoise = fbm(p * 0.95 + vec2(11.3, 2.7));
            float puddleMask = smoothstep(0.48, 0.62, puddleNoise);
            albedo = mix(albedo, albedo * vec3(0.42, 0.46, 0.40), puddleMask);
            roughness = mix(roughness, 0.10, puddleMask);
            specStrength = mix(specStrength, 0.85, puddleMask);
            // Gentle water ripple normal on puddles
            float rip = sin(p.x * 16.0 + uTime * 1.1) * cos(p.y * 16.0 - uTime * 0.8) * 0.015 * puddleMask;
            N = normalize(N + vec3(rip, 0.0, rip));
        } else if (vAux > 0.2) {
            // Generally damp sunken carpet
            albedo *= vec3(0.84, 0.88, 0.80);
            roughness = 0.76;
            specStrength = 0.14;
        }
    }
    else if (matId == 2) {
        // MAT_CEILING: Suspended 0.9m x 0.9m acoustic drop-ceiling grid tiles
        vec2 p = vWorldPos.xz;
        vec2 tileUV = fract(p / 0.9);
        vec2 tileId = floor(p / 0.9);
        float tileHash = hash21(tileId);

        float border = max(
            step(tileUV.x, 0.032) + step(0.968, tileUV.x),
            step(tileUV.y, 0.032) + step(0.968, tileUV.y)
        );
        border = clamp(border, 0.0, 1.0);

        float speckle = valueNoise(p * 36.0) * 0.6 + valueNoise(p * 95.0) * 0.4;
        float waterRing = fbm(p * 0.7 + vec2(5.0, 1.4));

        vec3 tileColor = vec3(0.70, 0.67, 0.54) * (0.90 + 0.16 * speckle);
        // Water-stained tiles
        if (tileHash > 0.78) {
            tileColor = mix(tileColor, vec3(0.44, 0.41, 0.28), 0.55 * smoothstep(0.3, 0.7, waterRing));
        }
        // Occasional eerie missing/darkened ceiling tile revealing dark void above
        if (tileHash < 0.055 && border < 0.5) {
            tileColor = vec3(0.04, 0.042, 0.038);
        }

        vec3 mullionColor = vec3(0.38, 0.37, 0.32);
        albedo = mix(tileColor, mullionColor, border);
        if (vAux > 0.5) albedo *= vec3(0.88, 0.92, 0.84);
        roughness = mix(0.90, 0.45, border);
        specStrength = mix(0.04, 0.22, border);
    }
    else if (matId == 3) {
        // MAT_FLUOR_PANEL: Emissive fluorescent ceiling troffer (aligned 1:1 with point light)
        int mode = int(floor(vAux + 0.01));
        float phase = fract(vAux) * 10.0;

        float tube1 = exp(-pow((vUV.y - 0.30) * 7.5, 2.0));
        float tube2 = exp(-pow((vUV.y - 0.70) * 7.5, 2.0));
        float endFade = smoothstep(0.0, 0.08, vUV.x) * smoothstep(1.0, 0.92, vUV.x);
        float diffuserGrid = 0.92 + 0.08 * sin(vUV.x * 75.0) * sin(vUV.y * 35.0);
        float tubePattern = clamp(0.42 + 0.68 * max(tube1, tube2), 0.0, 1.15) * endFade * diffuserGrid;

        if (mode == 2) {
            // Dead / broken fluorescent fixture
            float crack = smoothstep(0.02, 0.0, abs(vUV.y - 0.5 - 0.18 * sin(vUV.x * 9.0)));
            albedo = vec3(0.18, 0.19, 0.16) * (1.0 - crack * 0.45);
            emissive = vec3(0.01, 0.012, 0.01);
            roughness = 0.35;
            specStrength = 0.30;
        } else {
            float ballast = 1.0;
            if (mode == 1) {
                // Smooth low-frequency localized ballast dip (strictly NO sudden full-screen flash)
                float slowWave = 0.5 + 0.5 * sin(uTime * 2.1 + phase);
                float microDip = 0.5 + 0.5 * sin(uTime * 7.3 + phase * 2.7);
                ballast = 0.55 + 0.30 * slowWave + 0.10 * microDip;
            }
            vec3 tubeCol = vec3(1.0, 0.97, 0.80);
            albedo = tubeCol;
            emissive = tubeCol * (1.85 * tubePattern * ballast);
        }
    }
    else if (matId == 4) {
        // MAT_BASEBOARD: Dark brown rubber/wood baseboard
        float groove = smoothstep(0.01, 0.0, abs(vUV.y - 0.10));
        albedo = vec3(0.19, 0.15, 0.10) * (0.92 + 0.14 * valueNoise(vUV * 20.0)) * (1.0 - groove * 0.25);
        roughness = 0.55;
        specStrength = 0.18;
    }
    else if (matId == 5) {
        // MAT_METAL_FRAME: Brushed dull industrial metal
        float brush = valueNoise(vec2(vUV.x * 60.0, vUV.y * 8.0));
        albedo = vec3(0.32, 0.33, 0.30) * (0.85 + 0.25 * brush);
        roughness = 0.42;
        specStrength = 0.38;
    }
    else if (matId == 6) {
        // MAT_MAINT_DOOR: Sealed eerie maintenance door
        vec2 p = vUV - 0.5;
        float upperPanel = smoothstep(0.015, 0.0, abs(sdBox2D(p - vec2(0.0, 0.20), vec2(0.32, 0.18))));
        float lowerPanel = smoothstep(0.015, 0.0, abs(sdBox2D(p - vec2(0.0, -0.22), vec2(0.32, 0.18))));
        float grime = fbm(vUV * 6.0 + vec2(2.3, 8.1));
        vec3 doorCol = (vAux > 0.5) ? vec3(0.36, 0.39, 0.34) : vec3(0.42, 0.38, 0.30);
        albedo = doorCol * (0.78 + 0.32 * grime);
        albedo *= (1.0 - 0.30 * max(upperPanel, lowerPanel));
        // Subtle diagonal hazard stripe on variant 1
        if (vAux > 0.5 && abs(vUV.y - 0.47) < 0.045) {
            float hazard = step(0.5, fract((vUV.x + vUV.y) * 9.0));
            albedo = mix(vec3(0.14, 0.13, 0.11), vec3(0.66, 0.54, 0.18), hazard) * 0.78;
        }
        roughness = 0.60;
        specStrength = 0.22;
    }
    else if (matId == 7) {
        // MAT_VENT_GRILLE: Slatted wall ventilation duct
        float slats = step(0.45, fract(vUV.y * 10.0));
        float frame = step(vUV.x, 0.06) + step(0.94, vUV.x) + step(vUV.y, 0.08) + step(0.92, vUV.y);
        frame = clamp(frame, 0.0, 1.0);
        albedo = mix(vec3(0.05, 0.055, 0.05), vec3(0.44, 0.45, 0.41), max(slats * 0.75, frame));
        roughness = 0.48;
        specStrength = 0.28;
    }
    else if (matId == 8) {
        // MAT_EXIT_SIGN: Procedural glowing SDF EXIT / Arrow sign
        int variant = int(floor(vAux + 0.5));
        vec2 p = vUV - 0.5;
        p.x *= 2.2; // compensate aspect ratio (~2.4:1)
        float d = 1.0;
        if (variant == 1) {
            // Directional arrow + EXIT
            d = min(d, sdArrowLeft(p - vec2(-0.56, 0.0)));
            d = min(d, sdLetterE((p - vec2(-0.18, 0.0)) * 1.15));
            d = min(d, sdLetterX((p - vec2( 0.08, 0.0)) * 1.15));
            d = min(d, sdLetterI((p - vec2( 0.30, 0.0)) * 1.15));
            d = min(d, sdLetterT((p - vec2( 0.52, 0.0)) * 1.15));
        } else {
            d = min(d, sdLetterE(p - vec2(-0.46, 0.0)));
            d = min(d, sdLetterX(p - vec2(-0.14, 0.0)));
            d = min(d, sdLetterI(p - vec2( 0.14, 0.0)));
            d = min(d, sdLetterT(p - vec2( 0.42, 0.0)));
        }
        float glyph = smoothstep(0.015, -0.005, d);
        float halo = exp(-max(d, 0.0) * 14.0) * 0.35;
        vec3 glowCol = (variant == 2) ? vec3(0.96, 0.18, 0.14) : vec3(0.18, 0.96, 0.44);
        albedo = vec3(0.05, 0.06, 0.05);
        emissive = glowCol * (glyph * 2.1 + halo + 0.08);
        roughness = 0.3;
    }
    else if (matId == 9) {
        // MAT_PROP_WOOD: Vintage laminated office wood / archive cardboard
        float grain = fbm(vec2(vUV.x * 3.0, vUV.y * 18.0));
        vec3 colA = mix(vec3(0.44, 0.34, 0.22), vec3(0.54, 0.46, 0.31), vAux);
        albedo = colA * (0.78 + 0.34 * grain);
        roughness = 0.75;
        specStrength = 0.12;
    }
    else if (matId == 10) {
        // MAT_PROP_METAL: Dark brushed steel furniture legs
        albedo = vec3(0.24, 0.25, 0.24);
        roughness = 0.38;
        specStrength = 0.45;
    }
    else if (matId == 11) {
        // MAT_RAMP_FLOOR: Ribbed industrial non-slip damp ramp surface with side caution bands
        vec2 p = vWorldPos.xz;
        // Ribbed anti-slip grooves across slope
        float ribs = 0.5 + 0.5 * sin((p.x + p.y) * 28.0);
        float wear = fbm(p * 1.4);
        // Subtle faded yellow caution edge lines near local cell edges
        vec2 cellFrac = fract(p / 3.6);
        float edgeDist = min(min(cellFrac.x, 1.0 - cellFrac.x), min(cellFrac.y, 1.0 - cellFrac.y));
        float cautionLine = smoothstep(0.09, 0.06, edgeDist) * smoothstep(0.025, 0.045, edgeDist);

        vec3 baseRamp = vec3(0.36, 0.35, 0.30) * (0.85 + 0.18 * ribs) * (0.82 + 0.30 * wear);
        albedo = mix(baseRamp, vec3(0.68, 0.56, 0.22), cautionLine * 0.62);
        roughness = 0.58;
        specStrength = 0.26;
    }

    // ---- 2. Physically-Inspired Multi-Light Accumulation ----
    // Low murky ambient base so dark corridors feel genuinely moody and shadowy
    vec3 ambient = albedo * vec3(0.040, 0.039, 0.028) * ao;
    vec3 lighting = ambient + emissive;

    float shininess = mix(96.0, 10.0, roughness);

    for (int i = 0; i < uLightCount; ++i) {
        vec3 toLight = uLightPos[i] - vWorldPos;
        float dist = length(toLight);
        if (dist > 16.0) continue;

        // Vertical floor-isolation attenuation so lights on different elevations don't bleed through floors/ceilings
        float dy = uLightPos[i].y - vWorldPos.y;
        float levelFade = 1.0;
        if (uLightType[i] != 3) {
            if (dy < -0.35 || dy > 3.65) continue;
            levelFade = smoothstep(-0.35, 0.15, dy) * smoothstep(3.65, 3.05, dy);
        }

        vec3 L = toLight / max(dist, 0.001);
        float diff = max(dot(N, L), 0.0);

        // Distance attenuation (tighter falloff creates authentic Backrooms light pools & moody shadows)
        float att = 1.0 / (1.0 + 0.28 * dist + 0.165 * dist * dist);

        // Ceiling fluorescent panels project predominantly downward, plus gentle ambient bounce
        float dirShape = 1.0;
        if (uLightType[i] != 3) {
            float downCos = clamp(-L.y, 0.0, 1.0);
            dirShape = mix(0.22, 1.0, pow(downCos, 0.70));
        }

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength;

        vec3 lightRad = uLightColor[i] * uLightIntensity[i] * att * dirShape * levelFade;
        lighting += (albedo * diff + vec3(spec)) * lightRad * ao;

        // Soft ceiling bounce fill near bright fixtures so ceilings aren't pitch black
        if (matId == 2 && uLightType[i] != 3) {
            lighting += albedo * uLightColor[i] * uLightIntensity[i] * att * levelFade * 0.22;
        }
    }

    // ---- 3. Optional Handheld Flashlight Spotlight (F key) ----
    if (uFlashlightOn) {
        vec3 toCam = uViewPos - vWorldPos;
        float dist = length(toCam);
        vec3 L = toCam / max(dist, 0.001);
        float theta = dot(-L, normalize(uViewFront));
        float innerCut = 0.960; // ~16 deg
        float outerCut = 0.865; // ~30 deg
        float spot = clamp((theta - outerCut) / (innerCut - outerCut), 0.0, 1.0);
        spot = spot * spot;

        float att = 1.0 / (1.0 + 0.12 * dist + 0.042 * dist * dist);
        float diff = max(dot(N, L), 0.0);
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength;

        vec3 flashCol = vec3(1.0, 0.92, 0.76) * 2.85 * spot * att;
        lighting += (albedo * diff + vec3(spec)) * flashCol;
    }

    // ---- 4. Exponential-Squared Liminal Distance Fog ----
    float viewDist = length(uViewPos - vWorldPos);
    float fogFactor = exp(-pow(viewDist * uFogDensity, 2.0));
    fogFactor = clamp(fogFactor, 0.0, 1.0);

    // Emissive fixtures and EXIT signs slightly pierce through distant fog for uncanny depth cues
    vec3 finalColor = mix(uFogColor, lighting, fogFactor);
    if (matId == 3 || matId == 8) {
        finalColor += emissive * (1.0 - fogFactor) * 0.25;
    }

    FragColor = vec4(finalColor, 1.0);
}
