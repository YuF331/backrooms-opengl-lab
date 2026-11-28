#include "MinimapRenderer.h"

#include <algorithm>
#include <cmath>

MinimapRenderer::~MinimapRenderer() {
    cleanup();
}

void MinimapRenderer::cleanup() {
    if (staticVBO)  { glDeleteBuffers(1, &staticVBO); staticVBO = 0; }
    if (staticVAO)  { glDeleteVertexArrays(1, &staticVAO); staticVAO = 0; }
    if (dynamicVBO) { glDeleteBuffers(1, &dynamicVBO); dynamicVBO = 0; }
    if (dynamicVAO) { glDeleteVertexArrays(1, &dynamicVAO); dynamicVAO = 0; }
    if (shader)     { delete shader; shader = nullptr; }
    staticVertCount = 0;
}

void MinimapRenderer::init(const std::string& vertPath, const std::string& fragPath) {
    cleanup();
    shader = new Shader(vertPath.c_str(), fragPath.c_str());

    glGenVertexArrays(1, &staticVAO);
    glGenBuffers(1, &staticVBO);

    glGenVertexArrays(1, &dynamicVAO);
    glGenBuffers(1, &dynamicVBO);
    glBindVertexArray(dynamicVAO);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVBO);
    glBufferData(GL_ARRAY_BUFFER, 64 * sizeof(MinimapVertex), nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), reinterpret_cast<void*>(offsetof(MinimapVertex, pos)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), reinterpret_cast<void*>(offsetof(MinimapVertex, color)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

glm::vec2 MinimapRenderer::worldToMinimapNDC(float wx, float wz) const {
    float span = std::max(worldMaxXZ.x - worldMinXZ.x, worldMaxXZ.y - worldMinXZ.y);
    if (span < 1.0f) span = 1.0f;
    glm::vec2 center = 0.5f * (worldMinXZ + worldMaxXZ);
    // Map world X -> NDC +X, world Z -> NDC -Y (so North -Z is UP on the minimap!)
    float nx = ((wx - center.x) / (span * 0.56f));
    float ny = -((wz - center.y) / (span * 0.56f));
    return glm::vec2(nx, ny);
}

void MinimapRenderer::appendRect(std::vector<MinimapVertex>& out,
                                 glm::vec2 mn, glm::vec2 mx,
                                 const glm::vec4& color) const {
    out.push_back({ {mn.x, mn.y}, color });
    out.push_back({ {mx.x, mn.y}, color });
    out.push_back({ {mx.x, mx.y}, color });
    out.push_back({ {mn.x, mn.y}, color });
    out.push_back({ {mx.x, mx.y}, color });
    out.push_back({ {mn.x, mx.y}, color });
}

void MinimapRenderer::rebuildMapGeometry(const BackroomsMap& map) {
    float S = BackroomsMap::CELL_SIZE;
    int minGX = BackroomsMap::GRID_SIZE, maxGX = 0;
    int minGZ = BackroomsMap::GRID_SIZE, maxGZ = 0;

    for (int gz = 0; gz < BackroomsMap::GRID_SIZE; ++gz) {
        for (int gx = 0; gx < BackroomsMap::GRID_SIZE; ++gx) {
            if (!map.isWalkable(gx, gz)) continue;
            minGX = std::min(minGX, gx);
            maxGX = std::max(maxGX, gx);
            minGZ = std::min(minGZ, gz);
            maxGZ = std::max(maxGZ, gz);
        }
    }

    worldMinXZ = glm::vec2(static_cast<float>(minGX) * S, static_cast<float>(minGZ) * S);
    worldMaxXZ = glm::vec2(static_cast<float>(maxGX + 1) * S, static_cast<float>(maxGZ + 1) * S);

    std::vector<MinimapVertex> verts;
    verts.reserve(4096);

    // 1. Translucent dark panel backdrop & crisp border frame
    appendRect(verts, {-1.0f, -1.0f}, {1.0f, 1.0f}, {0.06f, 0.065f, 0.055f, 0.80f});
    float bw = 0.022f;
    glm::vec4 borderCol(0.76f, 0.72f, 0.48f, 0.88f);
    appendRect(verts, {-1.0f,  1.0f - bw}, { 1.0f,  1.0f}, borderCol);
    appendRect(verts, {-1.0f, -1.0f},      { 1.0f, -1.0f + bw}, borderCol);
    appendRect(verts, {-1.0f, -1.0f},      {-1.0f + bw, 1.0f}, borderCol);
    appendRect(verts, { 1.0f - bw, -1.0f}, { 1.0f,  1.0f}, borderCol);

    // 2. Walkable cells color-coded by elevation & type
    for (int gz = 0; gz < BackroomsMap::GRID_SIZE; ++gz) {
        for (int gx = 0; gx < BackroomsMap::GRID_SIZE; ++gx) {
            if (!map.isWalkable(gx, gz)) continue;
            const Cell& c = map.at(gx, gz);

            float pad = 0.06f * S;
            glm::vec2 p0 = worldToMinimapNDC(gx * S + pad, (gz + 1) * S - pad);
            glm::vec2 p1 = worldToMinimapNDC((gx + 1) * S - pad, gz * S + pad);
            glm::vec2 mn(std::min(p0.x, p1.x), std::min(p0.y, p1.y));
            glm::vec2 mx(std::max(p0.x, p1.x), std::max(p0.y, p1.y));

            glm::vec4 col;
            if (c.type == CellType::RAMP) {
                col = (c.zoneId == 2)
                    ? glm::vec4(0.32f, 0.62f, 0.66f, 0.94f)  // downward ramp (cool cyan-amber)
                    : glm::vec4(0.86f, 0.64f, 0.28f, 0.94f); // upward ramp (warm amber)
            } else if (c.level == -1) {
                col = glm::vec4(0.28f, 0.44f, 0.42f, 0.90f); // sunken damp level
            } else if (c.level == +1) {
                col = glm::vec4(0.76f, 0.72f, 0.50f, 0.90f); // upper mezzanine
            } else if (c.zoneId == 0) {
                col = glm::vec4(0.66f, 0.64f, 0.46f, 0.92f); // spawn lobby
            } else {
                col = glm::vec4(0.56f, 0.53f, 0.36f, 0.88f); // main corridors
            }
            appendRect(verts, mn, mx, col);

            // Subtle bright pip for lit fluorescent fixtures, dark pip for broken ones
            if (c.hasLight) {
                glm::vec2 ctr = 0.5f * (mn + mx);
                float r = 0.014f;
                glm::vec4 lCol = (c.lightMode == 2)
                    ? glm::vec4(0.16f, 0.14f, 0.14f, 0.95f)
                    : ((c.lightMode == 1) ? glm::vec4(0.95f, 0.78f, 0.30f, 0.95f)
                                          : glm::vec4(0.98f, 0.97f, 0.76f, 0.95f));
                appendRect(verts, ctr - glm::vec2(r), ctr + glm::vec2(r), lCol);
            }
        }
    }

    // 3. Draw closed walls between adjacent different-level cells as crisp dark divider bars
    glm::vec4 wallCol(0.14f, 0.13f, 0.10f, 0.95f);
    for (int gz = 0; gz < BackroomsMap::GRID_SIZE; ++gz) {
        for (int gx = 0; gx < BackroomsMap::GRID_SIZE; ++gx) {
            if (!map.isWalkable(gx, gz)) continue;
            if (!map.isOpenEdge(gx, gz, DIR_EAST) && map.isWalkable(gx + 1, gz)) {
                glm::vec2 a = worldToMinimapNDC((gx + 1) * S, (gz + 1) * S);
                glm::vec2 b = worldToMinimapNDC((gx + 1) * S, gz * S);
                appendRect(verts, {a.x - 0.008f, std::min(a.y, b.y)}, {a.x + 0.008f, std::max(a.y, b.y)}, wallCol);
            }
            if (!map.isOpenEdge(gx, gz, DIR_SOUTH) && map.isWalkable(gx, gz + 1)) {
                glm::vec2 a = worldToMinimapNDC(gx * S, (gz + 1) * S);
                glm::vec2 b = worldToMinimapNDC((gx + 1) * S, (gz + 1) * S);
                appendRect(verts, {std::min(a.x, b.x), a.y - 0.008f}, {std::max(a.x, b.x), a.y + 0.008f}, wallCol);
            }
        }
    }

    staticVertCount = verts.size();
    glBindVertexArray(staticVAO);
    glBindBuffer(GL_ARRAY_BUFFER, staticVBO);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(MinimapVertex)), verts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), reinterpret_cast<void*>(offsetof(MinimapVertex, pos)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MinimapVertex), reinterpret_cast<void*>(offsetof(MinimapVertex, color)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void MinimapRenderer::render(int windowWidth, int windowHeight,
                             const BackroomsMap& /*map*/,
                             const glm::vec3& playerPos,
                             const glm::vec3& playerFront) {
    if (!shader || !staticVAO) return;

    int mapSize = std::max(160, std::min(250, windowHeight / 3));
    int margin = 16;
    int vx = windowWidth - mapSize - margin;
    int vy = windowHeight - mapSize - margin;

    glViewport(vx, vy, mapSize, mapSize);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader->use();

    // Draw static map backdrop + cells + lights
    glBindVertexArray(staticVAO);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(staticVertCount));

    // Build dynamic player view cone + direction arrow
    glm::vec2 pNDC = worldToMinimapNDC(playerPos.x, playerPos.z);
    glm::vec2 fwd(playerFront.x, -playerFront.z); // -Z world is +Y minimap
    float flen = glm::length(fwd);
    if (flen < 1e-4f) fwd = glm::vec2(0.0f, 1.0f);
    else fwd /= flen;
    glm::vec2 right(fwd.y, -fwd.x);

    std::vector<MinimapVertex> dyn;
    // Soft translucent view cone
    glm::vec4 coneTipCol(1.0f, 0.92f, 0.55f, 0.42f);
    glm::vec4 coneFarCol(1.0f, 0.92f, 0.55f, 0.04f);
    float coneLen = 0.22f;
    float coneHalfW = 0.12f;
    dyn.push_back({ pNDC, coneTipCol });
    dyn.push_back({ pNDC + fwd * coneLen - right * coneHalfW, coneFarCol });
    dyn.push_back({ pNDC + fwd * coneLen + right * coneHalfW, coneFarCol });

    // Bright crimson-red player direction arrow
    glm::vec4 arrowCol(0.98f, 0.24f, 0.20f, 1.0f);
    glm::vec2 tip   = pNDC + fwd * 0.068f;
    glm::vec2 left  = pNDC - fwd * 0.036f - right * 0.042f;
    glm::vec2 rightPt = pNDC - fwd * 0.036f + right * 0.042f;
    dyn.push_back({ tip, arrowCol });
    dyn.push_back({ left, arrowCol });
    dyn.push_back({ rightPt, arrowCol });

    // White center dot for crisp readability
    glm::vec4 dotCol(1.0f, 1.0f, 1.0f, 1.0f);
    float dr = 0.016f;
    appendRect(dyn, pNDC - glm::vec2(dr), pNDC + glm::vec2(dr), dotCol);

    glBindVertexArray(dynamicVAO);
    glBindBuffer(GL_ARRAY_BUFFER, dynamicVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(dyn.size() * sizeof(MinimapVertex)), dyn.data());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(dyn.size()));

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, windowWidth, windowHeight);
}
