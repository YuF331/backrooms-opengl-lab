#ifndef MINIMAP_RENDERER_H
#define MINIMAP_RENDERER_H

#include "BackroomsMap.h"
#include "Shader.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

struct MinimapVertex {
    glm::vec2 pos;   // NDC [-1, 1] inside the minimap viewport
    glm::vec4 color;
};

class MinimapRenderer {
public:
    MinimapRenderer() = default;
    ~MinimapRenderer();

    void init(const std::string& vertPath, const std::string& fragPath);
    void rebuildMapGeometry(const BackroomsMap& map);
    void render(int windowWidth, int windowHeight,
                const BackroomsMap& map,
                const glm::vec3& playerPos,
                const glm::vec3& playerFront);
    void cleanup();

private:
    Shader* shader = nullptr;

    GLuint staticVAO = 0;
    GLuint staticVBO = 0;
    size_t staticVertCount = 0;

    GLuint dynamicVAO = 0;
    GLuint dynamicVBO = 0;

    glm::vec2 worldMinXZ = glm::vec2(0.0f);
    glm::vec2 worldMaxXZ = glm::vec2(1.0f);

    glm::vec2 worldToMinimapNDC(float wx, float wz) const;
    void appendRect(std::vector<MinimapVertex>& out,
                    glm::vec2 mn, glm::vec2 mx,
                    const glm::vec4& color) const;
};

#endif
