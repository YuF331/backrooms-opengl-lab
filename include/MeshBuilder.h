#ifndef MESH_BUILDER_H
#define MESH_BUILDER_H

#include "BackroomsMap.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

// Material IDs consumed by shaders/scene.frag for procedural texture generation
enum MaterialID {
    MAT_WALLPAPER    = 0,
    MAT_CARPET       = 1,
    MAT_CEILING      = 2,
    MAT_FLUOR_PANEL  = 3,
    MAT_BASEBOARD    = 4,
    MAT_METAL_FRAME  = 5,
    MAT_MAINT_DOOR   = 6,
    MAT_VENT_GRILLE  = 7,
    MAT_EXIT_SIGN    = 8,
    MAT_PROP_WOOD    = 9,
    MAT_PROP_METAL   = 10,
    MAT_RAMP_FLOOR   = 11,
    MAT_WALL_OUTLET  = 12
};

struct SceneVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float materialId;
    float aux; // extra per-surface parameter (puddle flag, light status, sign variant, grime level)
};

struct DustParticle {
    glm::vec3 basePos;
    float phase;
    float size;
    float brightness;
};

struct VolumetricVertex {
    glm::vec3 pos;
    glm::vec3 color;
    glm::vec2 uv; // u in [0,1] across width, v in [0,1] top->bottom
    float alpha;
    float phase; // >0 for aging-ballast modulated cones
};

class SceneMesh {
public:
    SceneMesh() = default;
    ~SceneMesh();

    SceneMesh(const SceneMesh&) = delete;
    SceneMesh& operator=(const SceneMesh&) = delete;

    void buildFromMap(const BackroomsMap& map, unsigned int seed);
    void drawWorld() const;
    void drawDust() const;
    void drawVolumetrics() const;
    void cleanup();

    size_t getVertexCount() const { return vertexCount; }
    size_t getDustCount() const { return dustCount; }

private:
    GLuint worldVAO = 0;
    GLuint worldVBO = 0;
    size_t vertexCount = 0;

    GLuint dustVAO = 0;
    GLuint dustVBO = 0;
    size_t dustCount = 0;

    GLuint volVAO = 0;
    GLuint volVBO = 0;
    size_t volVertCount = 0;

    void addQuad(std::vector<SceneVertex>& verts,
                 const glm::vec3& p0, const glm::vec3& p1,
                 const glm::vec3& p2, const glm::vec3& p3,
                 const glm::vec2& uv0, const glm::vec2& uv1,
                 const glm::vec2& uv2, const glm::vec2& uv3,
                 int matId, float aux = 0.0f);

    void addBox(std::vector<SceneVertex>& verts,
                const glm::vec3& minP, const glm::vec3& maxP,
                int matId, float aux = 0.0f);

    void addRotatedBox(std::vector<SceneVertex>& verts,
                       const glm::vec3& center, const glm::vec3& halfExtents,
                       float yawRad, int matId, float aux = 0.0f);

    void addFluorescentFixture(std::vector<SceneVertex>& verts,
                               const glm::vec3& ceilingCenter,
                               float slopePitchX, float slopePitchZ,
                               int lightMode, float lightPhase);

    void addWallFeatureGeometry(std::vector<SceneVertex>& verts,
                                const BackroomsMap& map,
                                const WallFeature& feat);

    void addPropGeometry(std::vector<SceneVertex>& verts,
                         const BackroomsMap& map,
                         int gx, int gz, const Cell& c);
};

#endif
