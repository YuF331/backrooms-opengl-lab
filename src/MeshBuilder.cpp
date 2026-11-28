#include "MeshBuilder.h"

#include <cmath>
#include <iostream>
#include <random>

SceneMesh::~SceneMesh() {
    cleanup();
}

void SceneMesh::cleanup() {
    if (worldVBO) { glDeleteBuffers(1, &worldVBO); worldVBO = 0; }
    if (worldVAO) { glDeleteVertexArrays(1, &worldVAO); worldVAO = 0; }
    if (dustVBO)  { glDeleteBuffers(1, &dustVBO); dustVBO = 0; }
    if (dustVAO)  { glDeleteVertexArrays(1, &dustVAO); dustVAO = 0; }
    if (volVBO)   { glDeleteBuffers(1, &volVBO); volVBO = 0; }
    if (volVAO)   { glDeleteVertexArrays(1, &volVAO); volVAO = 0; }
    vertexCount = 0;
    dustCount = 0;
    volVertCount = 0;
}

void SceneMesh::addQuad(std::vector<SceneVertex>& verts,
                        const glm::vec3& p0, const glm::vec3& p1,
                        const glm::vec3& p2, const glm::vec3& p3,
                        const glm::vec2& uv0, const glm::vec2& uv1,
                        const glm::vec2& uv2, const glm::vec2& uv3,
                        int matId, float aux) {
    glm::vec3 n = glm::cross(p1 - p0, p2 - p0);
    float len = glm::length(n);
    if (len < 1e-6f) n = glm::vec3(0.0f, 1.0f, 0.0f);
    else n /= len;

    float m = static_cast<float>(matId);
    verts.push_back({ p0, n, uv0, m, aux });
    verts.push_back({ p1, n, uv1, m, aux });
    verts.push_back({ p2, n, uv2, m, aux });
    verts.push_back({ p0, n, uv0, m, aux });
    verts.push_back({ p2, n, uv2, m, aux });
    verts.push_back({ p3, n, uv3, m, aux });
}

void SceneMesh::addBox(std::vector<SceneVertex>& verts,
                       const glm::vec3& mn, const glm::vec3& mx,
                       int matId, float aux) {
    float sx = mx.x - mn.x;
    float sy = mx.y - mn.y;
    float sz = mx.z - mn.z;

    // +Z (Front)
    addQuad(verts, {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z},
            {0, 0}, {sx, 0}, {sx, sy}, {0, sy}, matId, aux);
    // -Z (Back)
    addQuad(verts, {mx.x, mn.y, mn.z}, {mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z},
            {0, 0}, {sx, 0}, {sx, sy}, {0, sy}, matId, aux);
    // +X (Right)
    addQuad(verts, {mx.x, mn.y, mx.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z},
            {0, 0}, {sz, 0}, {sz, sy}, {0, sy}, matId, aux);
    // -X (Left)
    addQuad(verts, {mn.x, mn.y, mn.z}, {mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z},
            {0, 0}, {sz, 0}, {sz, sy}, {0, sy}, matId, aux);
    // +Y (Top)
    addQuad(verts, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}, {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z},
            {0, 0}, {sx, 0}, {sx, sz}, {0, sz}, matId, aux);
    // -Y (Bottom)
    addQuad(verts, {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z},
            {0, 0}, {sx, 0}, {sx, sz}, {0, sz}, matId, aux);
}

void SceneMesh::addRotatedBox(std::vector<SceneVertex>& verts,
                              const glm::vec3& center, const glm::vec3& h,
                              float yawRad, int matId, float aux) {
    float c = std::cos(yawRad);
    float s = std::sin(yawRad);
    auto xf = [&](float lx, float ly, float lz) -> glm::vec3 {
        return center + glm::vec3(lx * c - lz * s, ly, lx * s + lz * c);
    };

    glm::vec3 v000 = xf(-h.x, -h.y, -h.z);
    glm::vec3 v100 = xf( h.x, -h.y, -h.z);
    glm::vec3 v110 = xf( h.x,  h.y, -h.z);
    glm::vec3 v010 = xf(-h.x,  h.y, -h.z);
    glm::vec3 v001 = xf(-h.x, -h.y,  h.z);
    glm::vec3 v101 = xf( h.x, -h.y,  h.z);
    glm::vec3 v111 = xf( h.x,  h.y,  h.z);
    glm::vec3 v011 = xf(-h.x,  h.y,  h.z);

    float sx = h.x * 2.0f, sy = h.y * 2.0f, sz = h.z * 2.0f;
    addQuad(verts, v001, v101, v111, v011, {0,0}, {sx,0}, {sx,sy}, {0,sy}, matId, aux);
    addQuad(verts, v100, v000, v010, v110, {0,0}, {sx,0}, {sx,sy}, {0,sy}, matId, aux);
    addQuad(verts, v101, v100, v110, v111, {0,0}, {sz,0}, {sz,sy}, {0,sy}, matId, aux);
    addQuad(verts, v000, v001, v011, v010, {0,0}, {sz,0}, {sz,sy}, {0,sy}, matId, aux);
    addQuad(verts, v011, v111, v110, v010, {0,0}, {sx,0}, {sx,sz}, {0,sz}, matId, aux);
    addQuad(verts, v000, v100, v101, v001, {0,0}, {sx,0}, {sx,sz}, {0,sz}, matId, aux);
}

void SceneMesh::addFluorescentFixture(std::vector<SceneVertex>& verts,
                                      const glm::vec3& ceilCenter,
                                      float slopeX, float slopeZ,
                                      int lightMode, float lightPhase) {
    // Panel dimensions: 1.25m x 0.58m recessed ceiling troffer
    float hw = 0.62f;
    float hd = 0.29f;
    float drop = 0.055f;

    auto pt = [&](float dx, float dy, float dz) {
        return glm::vec3(ceilCenter.x + dx,
                         ceilCenter.y + dx * slopeX + dz * slopeZ + dy,
                         ceilCenter.z + dz);
    };

    // Metallic outer rim (outward-facing CCW quads so GL_CULL_FACE renders cleanly)
    float rw = hw + 0.05f;
    float rd = hd + 0.05f;
    // -Z side (outward normal -Z)
    addQuad(verts, pt(rw, -drop, -rd), pt(-rw, -drop, -rd), pt(-rw, 0.0f, -rd), pt(rw, 0.0f, -rd),
            {0,0}, {1,0}, {1,0.1f}, {0,0.1f}, MAT_METAL_FRAME, 0.0f);
    // +Z side (outward normal +Z)
    addQuad(verts, pt(-rw, -drop, rd), pt(rw, -drop, rd), pt(rw, 0.0f, rd), pt(-rw, 0.0f, rd),
            {0,0}, {1,0}, {1,0.1f}, {0,0.1f}, MAT_METAL_FRAME, 0.0f);
    // -X side (outward normal -X)
    addQuad(verts, pt(-rw, -drop, -rd), pt(-rw, -drop, rd), pt(-rw, 0.0f, rd), pt(-rw, 0.0f, -rd),
            {0,0}, {1,0}, {1,0.1f}, {0,0.1f}, MAT_METAL_FRAME, 0.0f);
    // +X side (outward normal +X)
    addQuad(verts, pt(rw, -drop, rd), pt(rw, -drop, -rd), pt(rw, 0.0f, -rd), pt(rw, 0.0f, rd),
            {0,0}, {1,0}, {1,0.1f}, {0,0.1f}, MAT_METAL_FRAME, 0.0f);
    // Bottom rim collar frame around diffuser
    addQuad(verts, pt(-rw, -drop, -rd), pt(rw, -drop, -rd), pt(rw, -drop, rd), pt(-rw, -drop, rd),
            {0,0}, {1,0}, {1,1}, {0,1}, MAT_METAL_FRAME, 0.0f);

    // Glowing fluorescent diffuser face (pointing downward -Y)
    // Encode lightMode + fractional phase into aux: integer part = mode (0,1,2), fractional = phase/10
    float auxVal = static_cast<float>(lightMode) + std::fmod(lightPhase, 6.28f) * 0.1f;
    addQuad(verts,
            pt(-hw, -drop - 0.004f, -hd),
            pt( hw, -drop - 0.004f, -hd),
            pt( hw, -drop - 0.004f,  hd),
            pt(-hw, -drop - 0.004f,  hd),
            {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
            MAT_FLUOR_PANEL, auxVal);
}

void SceneMesh::addWallFeatureGeometry(std::vector<SceneVertex>& verts,
                                       const BackroomsMap& map,
                                       const WallFeature& feat) {
    const Cell& c = map.at(feat.gx, feat.gz);
    float S = BackroomsMap::CELL_SIZE;
    float H = BackroomsMap::CEIL_HEIGHT;
    float floorY = static_cast<float>(c.level) * BackroomsMap::LEVEL_STEP;
    glm::vec2 ctr = map.cellCenterXZ(feat.gx, feat.gz);

    // Wall basis: normal points INWARD from wall toward room center
    glm::vec3 inward(-static_cast<float>(BackroomsMap::DX[feat.dir]), 0.0f, -static_cast<float>(BackroomsMap::DZ[feat.dir]));
    glm::vec3 right = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), inward);
    glm::vec3 wallOrigin(ctr.x - inward.x * (S * 0.5f), floorY, ctr.y - inward.z * (S * 0.5f));

    auto wallQuad = [&](float u0, float u1, float y0, float y1, float offset, int matId, float aux) {
        glm::vec3 p0 = wallOrigin + right * u0 + glm::vec3(0.0f, y0, 0.0f) + inward * offset;
        glm::vec3 p1 = wallOrigin + right * u1 + glm::vec3(0.0f, y0, 0.0f) + inward * offset;
        glm::vec3 p2 = wallOrigin + right * u1 + glm::vec3(0.0f, y1, 0.0f) + inward * offset;
        glm::vec3 p3 = wallOrigin + right * u0 + glm::vec3(0.0f, y1, 0.0f) + inward * offset;
        addQuad(verts, p0, p1, p2, p3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, matId, aux);
    };

    if (feat.kind == 1) {
        // Sealed Maintenance Door (frame + recessed metallic panel + handle)
        float dw = 0.52f;
        float dh = 2.18f;
        float fw = 0.08f;
        // Frame trim
        wallQuad(-dw - fw, -dw, 0.0f, dh + fw, 0.045f, MAT_METAL_FRAME, 0.0f);
        wallQuad( dw, dw + fw,  0.0f, dh + fw, 0.045f, MAT_METAL_FRAME, 0.0f);
        wallQuad(-dw - fw, dw + fw, dh, dh + fw, 0.045f, MAT_METAL_FRAME, 0.0f);
        // Door slab
        wallQuad(-dw, dw, 0.02f, dh, 0.025f, MAT_MAINT_DOOR, static_cast<float>(feat.variant));
        // Metallic door handle bar
        glm::vec3 hPos = wallOrigin + right * (dw - 0.14f) + glm::vec3(0.0f, 1.02f, 0.0f) + inward * 0.07f;
        addBox(verts, hPos - glm::vec3(0.04f, 0.025f, 0.04f), hPos + glm::vec3(0.04f, 0.025f, 0.04f), MAT_PROP_METAL, 0.0f);
    } else if (feat.kind == 2) {
        // Wall ventilation grille (upper wall near ceiling)
        wallQuad(-0.36f, 0.36f, H - 0.62f, H - 0.24f, 0.02f, MAT_VENT_GRILLE, 0.0f);
    } else if (feat.kind == 3) {
        // Glowing Procedural EXIT / Arrow Sign box mounted near ceiling
        float sw = 0.34f;
        float sh = 0.14f;
        float cy = H - 0.44f;
        // Housing sides (dark frame)
        wallQuad(-sw - 0.02f, sw + 0.02f, cy - sh - 0.02f, cy + sh + 0.02f, 0.03f, MAT_METAL_FRAME, 0.0f);
        // Glowing sign face
        wallQuad(-sw, sw, cy - sh, cy + sh, 0.055f, MAT_EXIT_SIGN, static_cast<float>(feat.variant));
    }
}

void SceneMesh::addPropGeometry(std::vector<SceneVertex>& verts,
                                const BackroomsMap& map,
                                int gx, int gz, const Cell& c) {
    if (c.propType == 0) return;

    float floorY = static_cast<float>(c.level) * BackroomsMap::LEVEL_STEP;
    float H = BackroomsMap::CEIL_HEIGHT;
    glm::vec2 ctr = map.cellCenterXZ(gx, gz);

    if (c.propType == 1) {
        // Architectural Backrooms Structural Pillar (wallpapered column + dark baseboard + crown collar)
        float pw = 0.32f;
        addBox(verts,
               {ctr.x - pw, floorY + 0.14f, ctr.y - pw},
               {ctr.x + pw, floorY + H - 0.10f, ctr.y + pw},
               MAT_WALLPAPER, (c.level == -1) ? 1.0f : 0.0f);
        // Baseboard collar
        addBox(verts,
               {ctr.x - pw - 0.025f, floorY, ctr.y - pw - 0.025f},
               {ctr.x + pw + 0.025f, floorY + 0.15f, ctr.y + pw + 0.025f},
               MAT_BASEBOARD, 0.0f);
        // Crown collar
        addBox(verts,
               {ctr.x - pw - 0.02f, floorY + H - 0.10f, ctr.y - pw - 0.02f},
               {ctr.x + pw + 0.02f, floorY + H, ctr.y + pw + 0.02f},
               MAT_METAL_FRAME, 0.0f);
        return;
    }

    // Dead-end props: offset slightly toward the back wall to match collision box
    int openD = DIR_NORTH;
    for (int d = 0; d < 4; ++d) {
        if (map.isOpenEdge(gx, gz, d)) { openD = d; break; }
    }
    int backD = (openD + 2) & 3;
    glm::vec2 pCtr = ctr + glm::vec2(static_cast<float>(BackroomsMap::DX[backD]),
                                     static_cast<float>(BackroomsMap::DZ[backD])) * 0.55f;

    if (c.propType == 2) {
        // Lonely abandoned folding office chair
        float yaw = c.propYaw;
        // Seat
        addRotatedBox(verts, {pCtr.x, floorY + 0.46f, pCtr.y}, {0.24f, 0.03f, 0.24f}, yaw, MAT_PROP_WOOD, 0.0f);
        // Backrest
        float s = std::sin(yaw), co = std::cos(yaw);
        glm::vec3 backOff(-(-0.21f) * s, 0.0f, (-0.21f) * co); // local -Z rotated
        addRotatedBox(verts, {pCtr.x - s * (-0.21f), floorY + 0.72f, pCtr.y + co * (-0.21f)},
                      {0.23f, 0.22f, 0.025f}, yaw, MAT_PROP_WOOD, 0.0f);
        // 4 Metal legs
        float lx[4] = {-0.20f, 0.20f, -0.20f, 0.20f};
        float lz[4] = {-0.20f, -0.20f, 0.20f, 0.20f};
        for (int i = 0; i < 4; ++i) {
            float rx = lx[i] * co - lz[i] * s;
            float rz = lx[i] * s + lz[i] * co;
            addRotatedBox(verts, {pCtr.x + rx, floorY + 0.23f, pCtr.y + rz}, {0.022f, 0.23f, 0.022f}, yaw, MAT_PROP_METAL, 0.0f);
        }
    } else if (c.propType == 3) {
        // Abandoned minimalist office desk
        float yaw = c.propYaw;
        float co = std::cos(yaw), s = std::sin(yaw);
        addRotatedBox(verts, {pCtr.x, floorY + 0.74f, pCtr.y}, {0.50f, 0.03f, 0.30f}, yaw, MAT_PROP_WOOD, 0.2f);
        float lx[4] = {-0.44f, 0.44f, -0.44f, 0.44f};
        float lz[4] = {-0.24f, -0.24f, 0.24f, 0.24f};
        for (int i = 0; i < 4; ++i) {
            float rx = lx[i] * co - lz[i] * s;
            float rz = lx[i] * s + lz[i] * co;
            addRotatedBox(verts, {pCtr.x + rx, floorY + 0.36f, pCtr.y + rz}, {0.028f, 0.36f, 0.028f}, yaw, MAT_PROP_METAL, 0.0f);
        }
    } else if (c.propType == 4) {
        // Stacked forgotten archive crates
        addRotatedBox(verts, {pCtr.x - 0.08f, floorY + 0.26f, pCtr.y}, {0.28f, 0.26f, 0.26f}, c.propYaw, MAT_PROP_WOOD, 0.6f);
        addRotatedBox(verts, {pCtr.x + 0.14f, floorY + 0.20f, pCtr.y + 0.12f}, {0.20f, 0.20f, 0.20f}, c.propYaw + 0.35f, MAT_PROP_WOOD, 0.8f);
        addRotatedBox(verts, {pCtr.x - 0.05f, floorY + 0.66f, pCtr.y - 0.02f}, {0.18f, 0.14f, 0.18f}, c.propYaw - 0.28f, MAT_PROP_WOOD, 0.4f);
    }
}

void SceneMesh::buildFromMap(const BackroomsMap& map, unsigned int seed) {
    cleanup();

    std::vector<SceneVertex> verts;
    verts.reserve(30000);

    float S = BackroomsMap::CELL_SIZE;
    float H = BackroomsMap::CEIL_HEIGHT;
    float baseH = 0.14f;

    for (int gz = 0; gz < BackroomsMap::GRID_SIZE; ++gz) {
        for (int gx = 0; gx < BackroomsMap::GRID_SIZE; ++gx) {
            if (!map.isWalkable(gx, gz)) continue;
            const Cell& c = map.at(gx, gz);

            float x0 = static_cast<float>(gx) * S;
            float x1 = x0 + S;
            float z0 = static_cast<float>(gz) * S;
            float z1 = z0 + S;

            // 4 corner floor heights
            float y00 = map.getCellCornerFloorY(gx, gz, 0.0f, 0.0f); // NW
            float y10 = map.getCellCornerFloorY(gx, gz, 1.0f, 0.0f); // NE
            float y01 = map.getCellCornerFloorY(gx, gz, 0.0f, 1.0f); // SW
            float y11 = map.getCellCornerFloorY(gx, gz, 1.0f, 1.0f); // SE

            float c00 = y00 + H;
            float c10 = y10 + H;
            float c01 = y01 + H;
            float c11 = y11 + H;

            // Floor quad (normal +Y)
            int floorMat = (c.type == CellType::RAMP) ? MAT_RAMP_FLOOR : MAT_CARPET;
            float floorAux = c.hasPuddle ? 1.0f : ((c.level == -1) ? 0.35f : 0.0f);
            addQuad(verts,
                    {x0, y00, z0}, {x0, y01, z1}, {x1, y11, z1}, {x1, y10, z0},
                    {x0, z0}, {x0, z1}, {x1, z1}, {x1, z0},
                    floorMat, floorAux);

            // Ceiling quad (normal -Y)
            float ceilAux = (c.level == -1) ? 1.0f : 0.0f;
            addQuad(verts,
                    {x0, c00, z0}, {x1, c10, z0}, {x1, c11, z1}, {x0, c01, z1},
                    {x0, z0}, {x1, z0}, {x1, z1}, {x0, z1},
                    MAT_CEILING, ceilAux);

            // Ceiling conduit pipe along corridors (subtle industrial liminal detail)
            if (c.type == CellType::FLAT && ((gx + gz) % 3 == 0)) {
                float pipeY = 0.5f * (c00 + c11) - 0.06f;
                addBox(verts,
                       {x0 + 0.15f, pipeY - 0.025f, z0 + 0.25f},
                       {x1 - 0.15f, pipeY + 0.025f, z0 + 0.30f},
                       MAT_METAL_FRAME, 0.0f);
            }

            // Solid walls + dark baseboards on every closed edge (tiny 0.004m inset prevents any coplanar z-fighting)
            float wallAux = (c.level == -1) ? 1.0f : 0.0f;
            float eps = 0.004f;

            // DIR_NORTH (z = z0 + eps, inward +Z)
            if (!map.isOpenEdge(gx, gz, DIR_NORTH)) {
                addQuad(verts, {x0, y00, z0 + eps}, {x1, y10, z0 + eps}, {x1, c10, z0 + eps}, {x0, c00, z0 + eps},
                        {0, 0}, {S, 0}, {S, H}, {0, H}, MAT_WALLPAPER, wallAux);
                addQuad(verts, {x0, y00, z0 + eps + 0.012f}, {x1, y10, z0 + eps + 0.012f},
                        {x1, y10 + baseH, z0 + eps + 0.012f}, {x0, y00 + baseH, z0 + eps + 0.012f},
                        {0, 0}, {S, 0}, {S, baseH}, {0, baseH}, MAT_BASEBOARD, 0.0f);
                // Human-scale wall electrical outlet or light switch on selected flat walls
                if (c.type != CellType::RAMP && ((gx * 7 + gz * 13) % 5 == 0)) {
                    bool isSwitch = ((gx + gz) % 2 == 0);
                    float wy = isSwitch ? (y00 + 1.24f) : (y00 + 0.36f);
                    float wx = x0 + (isSwitch ? 0.65f : S * 0.5f);
                    float hw = isSwitch ? 0.045f : 0.055f;
                    float hh = isSwitch ? 0.070f : 0.075f;
                    addQuad(verts,
                            {wx - hw, wy - hh, z0 + eps + 0.015f}, {wx + hw, wy - hh, z0 + eps + 0.015f},
                            {wx + hw, wy + hh, z0 + eps + 0.015f}, {wx - hw, wy + hh, z0 + eps + 0.015f},
                            {0, 0}, {1, 0}, {1, 1}, {0, 1}, MAT_WALL_OUTLET, isSwitch ? 1.0f : 0.0f);
                }
            }
            // DIR_SOUTH (z = z1 - eps, inward -Z)
            if (!map.isOpenEdge(gx, gz, DIR_SOUTH)) {
                addQuad(verts, {x1, y11, z1 - eps}, {x0, y01, z1 - eps}, {x0, c01, z1 - eps}, {x1, c11, z1 - eps},
                        {0, 0}, {S, 0}, {S, H}, {0, H}, MAT_WALLPAPER, wallAux);
                addQuad(verts, {x1, y11, z1 - eps - 0.012f}, {x0, y01, z1 - eps - 0.012f},
                        {x0, y01 + baseH, z1 - eps - 0.012f}, {x1, y11 + baseH, z1 - eps - 0.012f},
                        {0, 0}, {S, 0}, {S, baseH}, {0, baseH}, MAT_BASEBOARD, 0.0f);
                if (c.type != CellType::RAMP && ((gx * 11 + gz * 5) % 6 == 0)) {
                    float wy = y01 + 0.36f;
                    float wx = x0 + S * 0.5f;
                    addQuad(verts,
                            {wx + 0.055f, wy - 0.075f, z1 - eps - 0.015f}, {wx - 0.055f, wy - 0.075f, z1 - eps - 0.015f},
                            {wx - 0.055f, wy + 0.075f, z1 - eps - 0.015f}, {wx + 0.055f, wy + 0.075f, z1 - eps - 0.015f},
                            {0, 0}, {1, 0}, {1, 1}, {0, 1}, MAT_WALL_OUTLET, 0.0f);
                }
            }
            // DIR_WEST (x = x0 + eps, inward +X)
            if (!map.isOpenEdge(gx, gz, DIR_WEST)) {
                addQuad(verts, {x0 + eps, y01, z1}, {x0 + eps, y00, z0}, {x0 + eps, c00, z0}, {x0 + eps, c01, z1},
                        {0, 0}, {S, 0}, {S, H}, {0, H}, MAT_WALLPAPER, wallAux);
                addQuad(verts, {x0 + eps + 0.012f, y01, z1}, {x0 + eps + 0.012f, y00, z0},
                        {x0 + eps + 0.012f, y00 + baseH, z0}, {x0 + eps + 0.012f, y01 + baseH, z1},
                        {0, 0}, {S, 0}, {S, baseH}, {0, baseH}, MAT_BASEBOARD, 0.0f);
            }
            // DIR_EAST (x = x1 - eps, inward -X)
            if (!map.isOpenEdge(gx, gz, DIR_EAST)) {
                addQuad(verts, {x1 - eps, y10, z0}, {x1 - eps, y11, z1}, {x1 - eps, c11, z1}, {x1 - eps, c10, z0},
                        {0, 0}, {S, 0}, {S, H}, {0, H}, MAT_WALLPAPER, wallAux);
                addQuad(verts, {x1 - eps - 0.012f, y10, z0}, {x1 - eps - 0.012f, y11, z1},
                        {x1 - eps - 0.012f, y11 + baseH, z1}, {x1 - eps - 0.012f, y10 + baseH, z0},
                        {0, 0}, {S, 0}, {S, baseH}, {0, baseH}, MAT_BASEBOARD, 0.0f);
            }

            // Iconic Backrooms overhead partition lintel headers at Room <-> Corridor transitions
            // (drops 0.45m from ceiling: visually breaks uniform tunnel silhouette, zero walking obstruction)
            if (c.type == CellType::ROOM) {
                float beamDrop = 0.44f;
                float beamThick = 0.16f;
                if (map.isOpenEdge(gx, gz, DIR_EAST) && map.at(gx + 1, gz).type == CellType::FLAT) {
                    addBox(verts, {x1 - beamThick * 0.5f, c10 - beamDrop, z0 + eps},
                           {x1 + beamThick * 0.5f, c10, z1 - eps}, MAT_WALLPAPER, wallAux);
                }
                if (map.isOpenEdge(gx, gz, DIR_WEST) && map.at(gx - 1, gz).type == CellType::FLAT) {
                    addBox(verts, {x0 - beamThick * 0.5f, c00 - beamDrop, z0 + eps},
                           {x0 + beamThick * 0.5f, c00, z1 - eps}, MAT_WALLPAPER, wallAux);
                }
                if (map.isOpenEdge(gx, gz, DIR_NORTH) && map.at(gx, gz - 1).type == CellType::FLAT) {
                    addBox(verts, {x0 + eps, c00 - beamDrop, z0 - beamThick * 0.5f},
                           {x1 - eps, c00, z0 + beamThick * 0.5f}, MAT_WALLPAPER, wallAux);
                }
                if (map.isOpenEdge(gx, gz, DIR_SOUTH) && map.at(gx, gz + 1).type == CellType::FLAT) {
                    addBox(verts, {x0 + eps, c01 - beamDrop, z1 - beamThick * 0.5f},
                           {x1 - eps, c01, z1 + beamThick * 0.5f}, MAT_WALLPAPER, wallAux);
                }
            }

            // Ceiling fluorescent fixture aligned 1:1 with LightSource
            if (c.hasLight) {
                glm::vec2 ctr = map.cellCenterXZ(gx, gz);
                float ceilY = map.getCeilingHeight(ctr.x, ctr.y);
                float slopeX = (y10 - y00) / S;
                float slopeZ = (y01 - y00) / S;
                float phase = 0.0f;
                for (const auto& l : map.getLights()) {
                    if (l.gx == gx && l.gz == gz && l.mode != 3) {
                        phase = l.phase;
                        break;
                    }
                }
                addFluorescentFixture(verts, {ctr.x, ceilY, ctr.y}, slopeX, slopeZ, c.lightMode, phase);
            }

            // Interior props (pillars, chairs, desks, crates)
            addPropGeometry(verts, map, gx, gz, c);
        }
    }

    // Wall architectural features (sealed maintenance doors, vents, glowing EXIT signs)
    for (const auto& wf : map.getWallFeatures()) {
        addWallFeatureGeometry(verts, map, wf);
    }

    // Upload world geometry VBO/VAO
    vertexCount = verts.size();
    glGenVertexArrays(1, &worldVAO);
    glGenBuffers(1, &worldVBO);
    glBindVertexArray(worldVAO);
    glBindBuffer(GL_ARRAY_BUFFER, worldVBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(SceneVertex)), verts.data(), GL_STATIC_DRAW);

    // layout(location = 0) vec3 pos
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), reinterpret_cast<void*>(offsetof(SceneVertex, pos)));
    glEnableVertexAttribArray(0);
    // layout(location = 1) vec3 normal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), reinterpret_cast<void*>(offsetof(SceneVertex, normal)));
    glEnableVertexAttribArray(1);
    // layout(location = 2) vec2 uv
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), reinterpret_cast<void*>(offsetof(SceneVertex, uv)));
    glEnableVertexAttribArray(2);
    // layout(location = 3) float materialId
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), reinterpret_cast<void*>(offsetof(SceneVertex, materialId)));
    glEnableVertexAttribArray(3);
    // layout(location = 4) float aux
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(SceneVertex), reinterpret_cast<void*>(offsetof(SceneVertex, aux)));
    glEnableVertexAttribArray(4);

    glBindVertexArray(0);

    // Build atmospheric drifting dust motes under fluorescent fixtures
    std::mt19937 rng(seed ^ 0xA5A5A5A5u);
    std::uniform_real_distribution<float> distXZ(-1.45f, 1.45f);
    std::uniform_real_distribution<float> distY(0.35f, H - 0.25f);
    std::uniform_real_distribution<float> distPhase(0.0f, 6.28318f);
    std::uniform_real_distribution<float> distSize(2.2f, 5.5f);

    std::vector<DustParticle> dust;
    for (const auto& l : map.getLights()) {
        if (l.intensity <= 0.05f || l.mode == 3) continue;
        glm::vec2 ctr = map.cellCenterXZ(l.gx, l.gz);
        float baseY = map.getFloorHeight(ctr.x, ctr.y);
        for (int i = 0; i < 18; ++i) {
            DustParticle dp;
            dp.basePos = glm::vec3(ctr.x + distXZ(rng), baseY + distY(rng), ctr.y + distXZ(rng));
            dp.phase = distPhase(rng);
            dp.size = distSize(rng);
            dp.brightness = 0.45f + 0.55f * (static_cast<float>(rng() % 100) / 100.0f);
            dust.push_back(dp);
        }
    }

    dustCount = dust.size();
    glGenVertexArrays(1, &dustVAO);
    glGenBuffers(1, &dustVBO);
    glBindVertexArray(dustVAO);
    glBindBuffer(GL_ARRAY_BUFFER, dustVBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dust.size() * sizeof(DustParticle)), dust.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DustParticle), reinterpret_cast<void*>(offsetof(DustParticle, basePos)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(DustParticle), reinterpret_cast<void*>(offsetof(DustParticle, phase)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(DustParticle), reinterpret_cast<void*>(offsetof(DustParticle, size)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(DustParticle), reinterpret_cast<void*>(offsetof(DustParticle, brightness)));
    glEnableVertexAttribArray(3);

    glBindVertexArray(0);

    // Build soft downward volumetric fluorescent haze cones under active ceiling fixtures
    std::vector<VolumetricVertex> vol;
    auto pushVolQuad = [&](const glm::vec3& t0, const glm::vec3& t1,
                           const glm::vec3& b1, const glm::vec3& b0,
                           const glm::vec3& col, float topAlpha, float phase) {
        vol.push_back({ t0, col, {0.0f, 0.0f}, topAlpha, phase });
        vol.push_back({ t1, col, {1.0f, 0.0f}, topAlpha, phase });
        vol.push_back({ b1, col, {1.0f, 1.0f}, topAlpha, phase });
        vol.push_back({ t0, col, {0.0f, 0.0f}, topAlpha, phase });
        vol.push_back({ b1, col, {1.0f, 1.0f}, topAlpha, phase });
        vol.push_back({ b0, col, {0.0f, 1.0f}, topAlpha, phase });
    };

    for (const auto& l : map.getLights()) {
        if (l.intensity <= 0.05f || l.mode == 3) continue;
        glm::vec2 ctr = map.cellCenterXZ(l.gx, l.gz);
        float topY = map.getCeilingHeight(ctr.x, ctr.y) - 0.07f;
        float botY = topY - 1.50f;
        float tw = 0.62f, td = 0.30f;
        float bw = 1.35f, bd = 0.96f;
        float ph = (l.mode == 1) ? std::max(l.phase, 0.1f) : 0.0f;
        float alpha = 0.044f;

        glm::vec3 t0(ctr.x - tw, topY, ctr.y - td);
        glm::vec3 t1(ctr.x + tw, topY, ctr.y - td);
        glm::vec3 t2(ctr.x + tw, topY, ctr.y + td);
        glm::vec3 t3(ctr.x - tw, topY, ctr.y + td);

        glm::vec3 b0(ctr.x - bw, botY, ctr.y - bd);
        glm::vec3 b1(ctr.x + bw, botY, ctr.y - bd);
        glm::vec3 b2(ctr.x + bw, botY, ctr.y + bd);
        glm::vec3 b3(ctr.x - bw, botY, ctr.y + bd);

        pushVolQuad(t0, t1, b1, b0, l.color, alpha, ph);
        pushVolQuad(t1, t2, b2, b1, l.color, alpha, ph);
        pushVolQuad(t2, t3, b3, b2, l.color, alpha, ph);
        pushVolQuad(t3, t0, b0, b3, l.color, alpha, ph);
    }

    volVertCount = vol.size();
    glGenVertexArrays(1, &volVAO);
    glGenBuffers(1, &volVBO);
    glBindVertexArray(volVAO);
    glBindBuffer(GL_ARRAY_BUFFER, volVBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vol.size() * sizeof(VolumetricVertex)), vol.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VolumetricVertex), reinterpret_cast<void*>(offsetof(VolumetricVertex, pos)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(VolumetricVertex), reinterpret_cast<void*>(offsetof(VolumetricVertex, color)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(VolumetricVertex), reinterpret_cast<void*>(offsetof(VolumetricVertex, uv)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(VolumetricVertex), reinterpret_cast<void*>(offsetof(VolumetricVertex, alpha)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(VolumetricVertex), reinterpret_cast<void*>(offsetof(VolumetricVertex, phase)));
    glEnableVertexAttribArray(4);
    glBindVertexArray(0);

    std::cout << "[SceneMesh] Built " << vertexCount << " world vertices ("
              << (vertexCount / 3) << " triangles), " << dustCount
              << " dust motes, and " << (volVertCount / 6) << " volumetric haze planes." << std::endl;
}

void SceneMesh::drawWorld() const {
    if (!worldVAO || vertexCount == 0) return;
    glBindVertexArray(worldVAO);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertexCount));
    glBindVertexArray(0);
}

void SceneMesh::drawDust() const {
    if (!dustVAO || dustCount == 0) return;
    glBindVertexArray(dustVAO);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(dustCount));
    glBindVertexArray(0);
}

void SceneMesh::drawVolumetrics() const {
    if (!volVAO || volVertCount == 0) return;
    glBindVertexArray(volVAO);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(volVertCount));
    glBindVertexArray(0);
}
