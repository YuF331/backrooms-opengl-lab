#ifndef BACKROOMS_MAP_H
#define BACKROOMS_MAP_H

#include <glm/glm.hpp>
#include <string>
#include <vector>

enum class CellType {
    EMPTY = 0,
    FLAT  = 1,
    ROOM  = 2,
    RAMP  = 3
};

enum Direction {
    DIR_NORTH = 0, // -Z
    DIR_EAST  = 1, // +X
    DIR_SOUTH = 2, // +Z
    DIR_WEST  = 3  // -X
};

struct Cell {
    CellType type = CellType::EMPTY;
    int level = 0;            // -1 (sunken), 0 (main), +1 (upper)
    int rampDir = DIR_NORTH;  // direction of ascent (from rampY0 toward rampY1)
    float rampY0 = 0.0f;      // floor height at opposite(rampDir) edge
    float rampY1 = 0.0f;      // floor height at rampDir edge
    int zoneId = 0;           // semantic zone for HUD & atmosphere
    bool hasPuddle = false;
    bool hasLight = false;
    int lightMode = 0;        // 0 steady, 1 subtle ballast dip, 2 dead/broken
    int propType = 0;         // 0 none, 1 pillar, 2 chair, 3 desk, 4 crates
    float propYaw = 0.0f;
};

struct LightSource {
    glm::vec3 position;
    glm::vec3 color;
    float intensity;
    int mode;      // 0 steady, 1 gentle flicker, 2 dead, 3 exit sign accent
    float phase;
    int gx;
    int gz;
};

struct WallFeature {
    int gx;
    int gz;
    int dir;       // wall face direction
    int kind;      // 1 sealed maintenance door, 2 vent grille, 3 glowing EXIT sign
    int variant;   // e.g. EXIT vs Arrow Left vs Arrow Right
};

struct BoxCollider {
    glm::vec2 minXZ;
    glm::vec2 maxXZ;
};

struct MapStats {
    unsigned int seed = 0;
    int walkableCells = 0;
    int corridorCount = 0;
    int turnCount = 0;
    int branchCount = 0;
    int downRampCount = 0;
    int upRampCount = 0;
    int roomCount = 0;
    int lightCount = 0;
    bool connected = false;
};

struct Viewpoint {
    std::string filename;
    std::string title;
    glm::vec3 pos;
    float yaw;
    float pitch;
    bool flashlight;
};

class BackroomsMap {
public:
    static constexpr int GRID_SIZE = 23;
    static constexpr float CELL_SIZE = 3.6f;
    static constexpr float LEVEL_STEP = 1.6f;
    static constexpr float CEIL_HEIGHT = 3.1f;
    static constexpr float PLAYER_RADIUS = 0.42f;
    static constexpr float EYE_HEIGHT = 1.68f;

    static constexpr int DX[4] = { 0, 1, 0, -1 };
    static constexpr int DZ[4] = { -1, 0, 1, 0 };

    BackroomsMap();

    bool generate(unsigned int baseSeed);

    bool inBounds(int gx, int gz) const;
    bool isWalkable(int gx, int gz) const;
    const Cell& at(int gx, int gz) const;
    Cell& at(int gx, int gz);

    // Single source of truth for open passages vs solid walls
    bool isOpenEdge(int gx, int gz, int dir) const;

    // Exact floor height at an edge or continuous world (x, z)
    float getCellEdgeFloorY(int gx, int gz, int dir) const;
    float getCellCornerFloorY(int gx, int gz, float localX, float localZ) const;
    float getFloorHeight(float worldX, float worldZ) const;
    float getCeilingHeight(float worldX, float worldZ) const;

    // World <-> Grid helpers
    glm::vec2 cellCenterXZ(int gx, int gz) const;
    void worldToGrid(float worldX, float worldZ, int& gx, int& gz) const;

    // Collision resolution (circle vs wall segments + prop AABBs)
    glm::vec2 resolveCollision(glm::vec2 oldPos, glm::vec2 desiredPos, float radius) const;

    std::string getZoneName(float worldX, float worldZ) const;
    glm::vec3 getSpawnPosition() const { return spawnPos; }
    float getSpawnYaw() const { return spawnYaw; }

    const std::vector<LightSource>& getLights() const { return lights; }
    const std::vector<WallFeature>& getWallFeatures() const { return wallFeatures; }
    const std::vector<BoxCollider>& getPropColliders() const { return propColliders; }
    const MapStats& getStats() const { return stats; }

    // Automated scenic viewpoints across distinct zones & lighting conditions
    std::vector<Viewpoint> computeShowcaseViewpoints() const;

private:
    std::vector<Cell> cells;
    std::vector<LightSource> lights;
    std::vector<WallFeature> wallFeatures;
    std::vector<BoxCollider> propColliders;
    glm::vec3 spawnPos;
    float spawnYaw;
    int spawnGX, spawnGZ;
    MapStats stats;

    void clear();
    bool tryGenerateOnce(unsigned int seed);
    void populateLightsAndDetails(unsigned int seed);
    bool validateAndComputeStats();
};

#endif
