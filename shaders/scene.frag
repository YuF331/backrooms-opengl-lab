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

// ---- Procedural Hash, Value Noise, fBM & 2D SDFs (zero external textures) ----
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
        // MAT_WALLPAPER: Iconic 2002 Oshkosh / Level 0 Mono-Yellow Wallpaper
        // Alternating vertical bands with upward arrow/chevron motif, hollow diamonds & vertical dotted dividers
        vec2 uv = vUV;
        vec2 tile = uv * vec2(3.2, 2.8);
        vec2 cellId = floor(tile);
        vec2 cell = fract(tile) - 0.5;
        float aa = max(length(fwidth(tile)) * 0.85, 0.015);

        // Band 1: Upward double-chevron arrow + vertical stem (classic Backrooms motif)
        float chev1 = abs(abs(cell.x) * 1.35 + (cell.y - 0.06) - 0.24);
        float chev2 = abs(abs(cell.x) * 1.35 + (cell.y + 0.14) - 0.24);
        float inSpan = step(abs(cell.x), 0.23);
        float arrowMask = (smoothstep(0.045 + aa, 0.012, chev1) + smoothstep(0.045 + aa, 0.012, chev2)) * inSpan;
        float stem = smoothstep(0.024 + aa, 0.008, abs(cell.x)) * smoothstep(0.36, 0.28, abs(cell.y));

        // Band 2 (alternating columns): Hollow diamond + center dot
        float diamond = smoothstep(0.045 + aa, 0.012, abs(abs(cell.x) * 1.25 + abs(cell.y) * 0.95 - 0.25));
        float cDot = smoothstep(0.055 + aa, 0.02, length(cell));

        float colParity = mod(cellId.x, 2.0);
        float motif = mix(max(arrowMask * 0.78, stem * 0.52), max(diamond * 0.75, cDot * 0.55), colParity);

        // Vertical dotted divider line between columns
        float edgeX = abs(abs(cell.x) - 0.48);
        float dotY = abs(fract(tile.y * 4.0) - 0.5);
        float dottedLine = smoothstep(0.032 + aa, 0.008, edgeX) * smoothstep(0.28, 0.12, dotY);

        // Soft background vertical stripe + 0.9m wallpaper panel seams
        float stripe = 0.5 + 0.5 * sin(uv.x * 20.106);
        float seam = smoothstep(0.014, 0.0, abs(fract(uv.x / 0.9) - 0.5));

        // Organic damp stains, water-damage rings & rising moisture near baseboards
        // Use orthogonal (horizontal, vertical) wall coordinates so stains never streak diagonally
        vec2 wallWorldUV = vec2(vWorldPos.x + vWorldPos.z, vWorldPos.y);
        float grime = fbm(wallWorldUV * 0.78 + vec2(4.2, 1.7));
        float waterRing = smoothstep(0.54, 0.62, grime) * smoothstep(0.76, 0.63, grime);
        float lowDamp = smoothstep(0.92, 0.0, uv.y) * (0.45 + 0.55 * grime);
        float topDamp = smoothstep(2.55, 3.10, uv.y) * (0.35 + 0.65 * grime);

        // Sickly Oshkosh muted ochre-yellow palette
        vec3 baseYellow   = vec3(0.76, 0.69, 0.37);
        vec3 patternInk   = vec3(0.58, 0.51, 0.23);
        vec3 stripeTint   = vec3(0.69, 0.62, 0.31);
        albedo = mix(baseYellow, stripeTint, stripe * 0.32);
        albedo = mix(albedo, patternInk, clamp(motif * 0.44 + dottedLine * 0.32, 0.0, 0.62));

        // Damp olive-brown water stains (heavier in sunken level where vAux > 0.5)
        float dampWeight = mix(0.32, 0.62, step(0.5, vAux));
        vec3 dampTint = vec3(0.38, 0.36, 0.19);
        float stainAmt = clamp(lowDamp * dampWeight + topDamp * dampWeight * 0.55 + waterRing * dampWeight * 0.9, 0.0, 0.78);
        albedo = mix(albedo, dampTint, stainAmt);
        albedo *= (1.0 - seam * 0.18);

        // Paper grain + subtle water bubbling
        float micro = valueNoise(uv * 54.0) - 0.5;
        float bubble = (valueNoise(wallWorldUV * 2.8) - 0.5) * lowDamp;
        albedo *= (0.95 + 0.09 * micro);

        ao = 1.0 - lowDamp * 0.24 - smoothstep(2.70, 3.10, uv.y) * 0.22;
        roughness = mix(0.86, 0.50, lowDamp * 0.55);
        specStrength = 0.08;

        N = normalize(N + vec3(micro * 0.055 + bubble * 0.08, (motif - 0.3) * 0.03, micro * 0.055 + bubble * 0.08));
    }
    else if (matId == 1) {
        // MAT_CARPET: Tight-knit mildew-ridden synthetic Berber loop carpeting + reflective puddles
        vec2 p = vWorldPos.xz;
        float loopX = 0.5 + 0.5 * sin(p.x * 165.0);
        float loopZ = 0.5 + 0.5 * sin(p.y * 95.0 + floor(p.x * 26.0) * 1.7);
        float berber = loopX * 0.5 + loopZ * 0.5;
        float fiber = valueNoise(p * 38.0) * 0.55 + valueNoise(p * 96.0) * 0.45;
        float stain = fbm(p * 0.72 + vec2(3.1, 7.4));
        float tileSeam = max(
            smoothstep(0.014, 0.0, abs(fract(p.x / 1.8) - 0.5)),
            smoothstep(0.014, 0.0, abs(fract(p.y / 1.8) - 0.5))
        );

        vec3 dryCarpet = vec3(0.49, 0.43, 0.26);
        vec3 dampStain = vec3(0.29, 0.26, 0.15);
        albedo = mix(dryCarpet, dampStain, smoothstep(0.36, 0.74, stain));
        albedo *= (0.86 + 0.20 * fiber + 0.08 * berber) * (1.0 - tileSeam * 0.09);

        roughness = 0.94;
        specStrength = 0.04;
        N = normalize(N + vec3((loopX - 0.5) * 0.04, 0.0, (loopZ - 0.5) * 0.04));

        // Procedural wet water puddles (vAux > 0.75)
        if (vAux > 0.75) {
            float puddleNoise = fbm(p * 0.92 + vec2(11.3, 2.7));
            float puddleMask = smoothstep(0.47, 0.60, puddleNoise);
            albedo = mix(albedo, albedo * vec3(0.38, 0.43, 0.36), puddleMask);
            roughness = mix(roughness, 0.08, puddleMask);
            specStrength = mix(specStrength, 0.95, puddleMask);
            float rip = sin(p.x * 16.0 + uTime * 1.1) * cos(p.y * 16.0 - uTime * 0.8) * 0.012 * puddleMask;
            N = normalize(mix(N, vec3(rip, 1.0, rip), puddleMask));
        } else if (vAux > 0.2) {
            albedo *= vec3(0.83, 0.87, 0.79);
            roughness = 0.74;
            specStrength = 0.16;
        }
    }
    else if (matId == 2) {
        // MAT_CEILING: Suspended 0.9m x 0.9m porous acoustic drop-ceiling grid with recessed T-bars
        vec2 p = vWorldPos.xz;
        vec2 grid = p / 0.9;
        vec2 tileUV = fract(grid);
        vec2 tileId = floor(grid);
        float tileHash = hash21(tileId);
        float fw = max(length(fwidth(grid)) * 0.7, 0.004);

        float edgeDist = min(min(tileUV.x, 1.0 - tileUV.x), min(tileUV.y, 1.0 - tileUV.y));
        float tBar = smoothstep(0.036 + fw, 0.026, edgeDist);
        float recessShadow = smoothstep(0.068, 0.034, edgeDist) * (1.0 - tBar);

        // Acoustic mineral-fiber pinholes & porous speckle
        float speckle = valueNoise(p * 42.0) * 0.55 + valueNoise(p * 115.0) * 0.45;
        float pinholes = step(0.84, hash21(floor(p * 48.0)));
        float waterRing = fbm(p * 0.68 + vec2(5.0, 1.4));

        vec3 tileColor = vec3(0.71, 0.68, 0.55) * (0.90 + 0.15 * speckle) * (1.0 - pinholes * 0.18);
        if (tileHash > 0.74) {
            tileColor = mix(tileColor, vec3(0.42, 0.39, 0.26), 0.58 * smoothstep(0.32, 0.68, waterRing));
        }
        // Occasional missing dark void ceiling tile
        if (tileHash < 0.055 && tBar < 0.5) {
            tileColor = vec3(0.03, 0.032, 0.028);
        }

        vec3 mullionColor = vec3(0.36, 0.35, 0.30);
        albedo = mix(tileColor * (1.0 - recessShadow * 0.22), mullionColor, tBar);
        if (vAux > 0.5) albedo *= vec3(0.87, 0.91, 0.83);
        roughness = mix(0.92, 0.42, tBar);
        specStrength = mix(0.04, 0.25, tBar);
    }
    else if (matId == 3) {
        // MAT_FLUOR_PANEL: Emissive fluorescent ceiling troffer (aligned 1:1 with point light)
        int mode = int(floor(vAux + 0.01));
        float phase = fract(vAux) * 10.0;

        float tube1 = exp(-pow((vUV.y - 0.30) * 7.5, 2.0));
        float tube2 = exp(-pow((vUV.y - 0.70) * 7.5, 2.0));
        float endFade = smoothstep(0.0, 0.08, vUV.x) * smoothstep(1.0, 0.92, vUV.x);
        float diffuserGrid = 0.92 + 0.08 * sin(vUV.x * 75.0) * sin(vUV.y * 35.0);
        float tubePattern = clamp(0.45 + 0.70 * max(tube1, tube2), 0.0, 1.25) * endFade * diffuserGrid;

        if (mode == 2) {
            float crack = smoothstep(0.02, 0.0, abs(vUV.y - 0.5 - 0.18 * sin(vUV.x * 9.0)));
            albedo = vec3(0.16, 0.17, 0.14) * (1.0 - crack * 0.45);
            emissive = vec3(0.008, 0.010, 0.008);
            roughness = 0.35;
            specStrength = 0.30;
        } else {
            float ballast = 1.0;
            if (mode == 1) {
                float slowWave = 0.5 + 0.5 * sin(uTime * 2.1 + phase);
                float microDip = 0.5 + 0.5 * sin(uTime * 7.3 + phase * 2.7);
                ballast = 0.55 + 0.30 * slowWave + 0.10 * microDip;
            }
            vec3 tubeCol = vec3(1.0, 0.96, 0.76);
            albedo = tubeCol;
            // HDR emissive > 1.0 drives soft procedural bloom halo in postprocess.frag
            emissive = tubeCol * (2.35 * tubePattern * ballast);
        }
    }
    else if (matId == 4) {
        // MAT_BASEBOARD: Scuffed dark brown rubber/wood baseboard
        float groove = smoothstep(0.01, 0.0, abs(vUV.y - 0.10));
        albedo = vec3(0.18, 0.14, 0.09) * (0.92 + 0.14 * valueNoise(vUV * 20.0)) * (1.0 - groove * 0.25);
        roughness = 0.52;
        specStrength = 0.20;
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
        albedo = mix(vec3(0.04, 0.045, 0.04), vec3(0.44, 0.45, 0.41), max(slats * 0.75, frame));
        roughness = 0.48;
        specStrength = 0.28;
    }
    else if (matId == 8) {
        // MAT_EXIT_SIGN: Procedural glowing SDF EXIT / Arrow sign
        int variant = int(floor(vAux + 0.5));
        vec2 p = vUV - 0.5;
        p.x *= 2.2;
        float d = 1.0;
        if (variant == 1) {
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
        float halo = exp(-max(d, 0.0) * 14.0) * 0.38;
        vec3 glowCol = (variant == 2) ? vec3(0.98, 0.18, 0.14) : vec3(0.18, 0.98, 0.46);
        albedo = vec3(0.05, 0.06, 0.05);
        emissive = glowCol * (glyph * 2.5 + halo + 0.10);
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
        float ribs = 0.5 + 0.5 * sin((p.x + p.y) * 28.0);
        float wear = fbm(p * 1.4);
        vec2 cellFrac = fract(p / 3.6);
        float edgeDist = min(min(cellFrac.x, 1.0 - cellFrac.x), min(cellFrac.y, 1.0 - cellFrac.y));
        float cautionLine = smoothstep(0.09, 0.06, edgeDist) * smoothstep(0.025, 0.045, edgeDist);

        vec3 baseRamp = vec3(0.36, 0.35, 0.30) * (0.85 + 0.18 * ribs) * (0.82 + 0.30 * wear);
        albedo = mix(baseRamp, vec3(0.68, 0.56, 0.22), cautionLine * 0.62);
        roughness = 0.56;
        specStrength = 0.28;
    }
    else if (matId == 12) {
        // MAT_WALL_OUTLET: Human-scale procedural wall electrical outlet / light switch plate
        vec2 p = vUV - 0.5;
        float border = smoothstep(0.03, 0.01, abs(sdBox2D(p, vec2(0.44, 0.44))));
        vec3 plate = vec3(0.76, 0.72, 0.58) * (1.0 - border * 0.25);
        if (vAux < 0.5) {
            // Duplex power outlet (two socket recesses + prong slots)
            float topSock = smoothstep(0.02, 0.0, sdBox2D(p - vec2(0.0,  0.17), vec2(0.16, 0.11)));
            float botSock = smoothstep(0.02, 0.0, sdBox2D(p - vec2(0.0, -0.17), vec2(0.16, 0.11)));
            float s1 = smoothstep(0.01, 0.0, sdBox2D(p - vec2(-0.07,  0.19), vec2(0.018, 0.055)));
            float s2 = smoothstep(0.01, 0.0, sdBox2D(p - vec2( 0.07,  0.19), vec2(0.018, 0.055)));
            float s3 = smoothstep(0.01, 0.0, sdBox2D(p - vec2(-0.07, -0.15), vec2(0.018, 0.055)));
            float s4 = smoothstep(0.01, 0.0, sdBox2D(p - vec2( 0.07, -0.15), vec2(0.018, 0.055)));
            plate = mix(plate, vec3(0.62, 0.58, 0.46), max(topSock, botSock) * 0.45);
            plate = mix(plate, vec3(0.06, 0.06, 0.05), max(max(s1, s2), max(s3, s4)));
        } else {
            // Vintage wall light switch rocker
            float rocker = smoothstep(0.015, 0.0, sdBox2D(p, vec2(0.12, 0.24)));
            float slit   = smoothstep(0.012, 0.0, sdBox2D(p - vec2(0.0, -0.08), vec2(0.10, 0.03)));
            plate = mix(plate, vec3(0.84, 0.80, 0.66), rocker * 0.6);
            plate = mix(plate, vec3(0.28, 0.26, 0.20), slit);
        }
        albedo = plate;
        roughness = 0.45;
        specStrength = 0.26;
    }

    // ---- 2. Physically-Inspired Multi-Light Accumulation ----
    vec3 ambient = albedo * vec3(0.040, 0.039, 0.028) * ao;
    vec3 lighting = ambient + emissive;

    float shininess = mix(112.0, 10.0, roughness);

    for (int i = 0; i < uLightCount; ++i) {
        vec3 toLight = uLightPos[i] - vWorldPos;
        float dist = length(toLight);
        if (dist > 16.0) continue;

        float dy = uLightPos[i].y - vWorldPos.y;
        float levelFade = 1.0;
        if (uLightType[i] != 3) {
            if (dy < -0.35 || dy > 3.65) continue;
            levelFade = smoothstep(-0.35, 0.15, dy) * smoothstep(3.65, 3.05, dy);
        }

        vec3 L = toLight / max(dist, 0.001);
        float diff = max(dot(N, L), 0.0);

        float att = 1.0 / (1.0 + 0.28 * dist + 0.165 * dist * dist);

        float dirShape = 1.0;
        if (uLightType[i] != 3) {
            float downCos = clamp(-L.y, 0.0, 1.0);
            dirShape = mix(0.22, 1.0, pow(downCos, 0.70));
        }

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength;

        vec3 lightRad = uLightColor[i] * uLightIntensity[i] * att * dirShape * levelFade;
        lighting += (albedo * diff + vec3(spec)) * lightRad * ao;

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
        float innerCut = 0.960;
        float outerCut = 0.865;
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

    vec3 finalColor = mix(uFogColor, lighting, fogFactor);
    if (matId == 3 || matId == 8) {
        finalColor += emissive * (1.0 - fogFactor) * 0.28;
    }

    FragColor = vec4(finalColor, 1.0);
}
