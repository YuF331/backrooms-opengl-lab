#include "BackroomsMap.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <queue>
#include <random>
#include <set>

constexpr int BackroomsMap::DX[4];
constexpr int BackroomsMap::DZ[4];

namespace {
inline int oppDir(int d) { return (d + 2) & 3; }
inline int leftDir(int d) { return (d + 3) & 3; }
inline int rightDir(int d) { return (d + 1) & 3; }

float dirToYawDeg(int dir) {
    // Camera default: Yaw = -90 looks along -Z (DIR_NORTH), Yaw = 0 looks along +X (DIR_EAST)
    switch (dir) {
        case DIR_NORTH: return -90.0f;
        case DIR_EAST:  return 0.0f;
        case DIR_SOUTH: return 90.0f;
        case DIR_WEST:  return 180.0f;
        default:        return -90.0f;
    }
}

glm::vec2 closestPointOnSegment(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
    glm::vec2 ab = b - a;
    float len2 = glm::dot(ab, ab);
    if (len2 < 1e-8f) return a;
    float t = glm::clamp(glm::dot(p - a, ab) / len2, 0.0f, 1.0f);
    return a + t * ab;
}
} // namespace

BackroomsMap::BackroomsMap()
    : cells(GRID_SIZE * GRID_SIZE),
      spawnPos(0.0f, EYE_HEIGHT, 0.0f),
      spawnYaw(-90.0f),
      spawnGX(GRID_SIZE / 2),
      spawnGZ(GRID_SIZE / 2) {}

void BackroomsMap::clear() {
    cells.assign(GRID_SIZE * GRID_SIZE, Cell{});
    lights.clear();
    wallFeatures.clear();
    propColliders.clear();
    stats = MapStats{};
}

bool BackroomsMap::inBounds(int gx, int gz) const {
    return gx >= 0 && gx < GRID_SIZE && gz >= 0 && gz < GRID_SIZE;
}

bool BackroomsMap::isWalkable(int gx, int gz) const {
    if (!inBounds(gx, gz)) return false;
    return at(gx, gz).type != CellType::EMPTY;
}

const Cell& BackroomsMap::at(int gx, int gz) const {
    return cells[static_cast<size_t>(gz) * GRID_SIZE + gx];
}

Cell& BackroomsMap::at(int gx, int gz) {
    return cells[static_cast<size_t>(gz) * GRID_SIZE + gx];
}

float BackroomsMap::getCellEdgeFloorY(int gx, int gz, int dir) const {
    const Cell& c = at(gx, gz);
    if (c.type == CellType::RAMP) {
        if (dir == c.rampDir) return c.rampY1;
        if (dir == oppDir(c.rampDir)) return c.rampY0;
        return 0.5f * (c.rampY0 + c.rampY1);
    }
    return static_cast<float>(c.level) * LEVEL_STEP;
}

float BackroomsMap::getCellCornerFloorY(int gx, int gz, float localX, float localZ) const {
    const Cell& c = at(gx, gz);
    if (c.type != CellType::RAMP) {
        return static_cast<float>(c.level) * LEVEL_STEP;
    }
    float t = 0.0f;
    switch (c.rampDir) {
        case DIR_NORTH: t = 1.0f - localZ; break;
        case DIR_SOUTH: t = localZ; break;
        case DIR_EAST:  t = localX; break;
        case DIR_WEST:  t = 1.0f - localX; break;
    }
    t = glm::clamp(t, 0.0f, 1.0f);
    return c.rampY0 + (c.rampY1 - c.rampY0) * t;
}

bool BackroomsMap::isOpenEdge(int gx, int gz, int dir) const {
    if (!isWalkable(gx, gz)) return false;
    int nx = gx + DX[dir];
    int nz = gz + DZ[dir];
    if (!isWalkable(nx, nz)) return false;

    const Cell& a = at(gx, gz);
    const Cell& b = at(nx, nz);
    int opp = oppDir(dir);

    if (a.type == CellType::RAMP) {
        if (dir != a.rampDir && dir != oppDir(a.rampDir)) return false;
    }
    if (b.type == CellType::RAMP) {
        if (opp != b.rampDir && opp != oppDir(b.rampDir)) return false;
    }

    float ya = getCellEdgeFloorY(gx, gz, dir);
    float yb = getCellEdgeFloorY(nx, nz, opp);
    return std::fabs(ya - yb) < 0.05f;
}

glm::vec2 BackroomsMap::cellCenterXZ(int gx, int gz) const {
    return glm::vec2((static_cast<float>(gx) + 0.5f) * CELL_SIZE,
                     (static_cast<float>(gz) + 0.5f) * CELL_SIZE);
}

void BackroomsMap::worldToGrid(float worldX, float worldZ, int& gx, int& gz) const {
    gx = static_cast<int>(std::floor(worldX / CELL_SIZE));
    gz = static_cast<int>(std::floor(worldZ / CELL_SIZE));
}

float BackroomsMap::getFloorHeight(float worldX, float worldZ) const {
    int gx, gz;
    worldToGrid(worldX, worldZ, gx, gz);
    if (!isWalkable(gx, gz)) {
        return 0.0f;
    }
    float localX = (worldX / CELL_SIZE) - static_cast<float>(gx);
    float localZ = (worldZ / CELL_SIZE) - static_cast<float>(gz);
    return getCellCornerFloorY(gx, gz, localX, localZ);
}

float BackroomsMap::getCeilingHeight(float worldX, float worldZ) const {
    return getFloorHeight(worldX, worldZ) + CEIL_HEIGHT;
}

std::string BackroomsMap::getZoneName(float worldX, float worldZ) const {
    int gx, gz;
    worldToGrid(worldX, worldZ, gx, gz);
    if (!isWalkable(gx, gz)) return "Void";
    const Cell& c = at(gx, gz);
    if (c.type == CellType::RAMP) {
        return (c.zoneId == 2) ? "Downward Ramp (0 -> -1)" : "Upward Ramp (0 -> +1)";
    }
    switch (c.zoneId) {
        case 0: return "Spawn Lobby";
        case 1: return "Main Corridor";
        case 2: return "Sunken Approach";
        case 3: return (c.type == CellType::ROOM) ? "Sunken Damp Hall (-1)" : "Sunken Corridor (-1)";
        case 4: return "Upper Approach";
        case 5: return (c.type == CellType::ROOM) ? "Upper Mezzanine (+1)" : "Upper Corridor (+1)";
        case 6: return "Anomaly Alcove";
        default: return "Backrooms Level 0";
    }
}

bool BackroomsMap::generate(unsigned int baseSeed) {
    for (unsigned int attempt = 0; attempt < 256; ++attempt) {
        unsigned int s = baseSeed + attempt * 7919u;
        if (tryGenerateOnce(s)) {
            stats.seed = s;
            std::cout << "[BackroomsMap] Generated valid layout! Seed=" << stats.seed
                      << " | Walkable=" << stats.walkableCells
                      << " | Corridors=" << stats.corridorCount
                      << " | Turns=" << stats.turnCount
                      << " | Branches=" << stats.branchCount
                      << " | DownRamps=" << stats.downRampCount
                      << " | UpRamps=" << stats.upRampCount
                      << " | Lights=" << stats.lightCount
                      << " | Connected=" << (stats.connected ? "YES" : "NO")
                      << std::endl;
            return true;
        }
    }
    std::cerr << "[BackroomsMap] ERROR: Failed to generate valid map after 256 attempts!" << std::endl;
    return false;
}

bool BackroomsMap::tryGenerateOnce(unsigned int seed) {
    clear();
    std::mt19937 rng(seed);

    auto canPlace = [&](int gx, int gz) -> bool {
        return gx >= 1 && gx <= GRID_SIZE - 2 && gz >= 1 && gz <= GRID_SIZE - 2 && at(gx, gz).type == CellType::EMPTY;
    };

    auto setFlat = [&](int gx, int gz, int level, int zoneId, CellType t = CellType::FLAT) {
        Cell& c = at(gx, gz);
        c.type = t;
        c.level = level;
        c.zoneId = zoneId;
    };

    // Helper: carve a straight run of FLAT cells starting one step from (sx, sz) in dir
    auto carveRun = [&](int& cx, int& cz, int dir, int maxLen, int level, int zoneId) -> int {
        int carved = 0;
        for (int i = 0; i < maxLen; ++i) {
            int nx = cx + DX[dir];
            int nz = cz + DZ[dir];
            if (!canPlace(nx, nz)) break;
            setFlat(nx, nz, level, zoneId, CellType::FLAT);
            cx = nx;
            cz = nz;
            carved++;
        }
        return carved;
    };

    // Helper: carve a 2-cell ramp + 1 landing flat cell (total 3 empty cells needed along dir)
    auto carveRampAndLanding = [&](int& cx, int& cz, int travelDir, int fromLevel, int toLevel, int rampZone, int landingZone) -> bool {
        int x1 = cx + DX[travelDir], z1 = cz + DZ[travelDir];
        int x2 = x1 + DX[travelDir], z2 = z1 + DZ[travelDir];
        int x3 = x2 + DX[travelDir], z3 = z2 + DZ[travelDir];
        if (!canPlace(x1, z1) || !canPlace(x2, z2) || !canPlace(x3, z3)) return false;

        float yFrom = static_cast<float>(fromLevel) * LEVEL_STEP;
        float yTo   = static_cast<float>(toLevel) * LEVEL_STEP;
        float yMid  = 0.5f * (yFrom + yTo);

        bool ascending = (toLevel > fromLevel);
        int ascDir = ascending ? travelDir : oppDir(travelDir);

        Cell& r1 = at(x1, z1);
        r1.type = CellType::RAMP;
        r1.level = fromLevel;
        r1.rampDir = ascDir;
        r1.zoneId = rampZone;
        if (ascending) {
            r1.rampY0 = yFrom;
            r1.rampY1 = yMid;
        } else {
            r1.rampY0 = yMid;
            r1.rampY1 = yFrom;
        }

        Cell& r2 = at(x2, z2);
        r2.type = CellType::RAMP;
        r2.level = toLevel;
        r2.rampDir = ascDir;
        r2.zoneId = rampZone;
        if (ascending) {
            r2.rampY0 = yMid;
            r2.rampY1 = yTo;
        } else {
            r2.rampY0 = yTo;
            r2.rampY1 = yMid;
        }

        setFlat(x3, z3, toLevel, landingZone, CellType::FLAT);
        cx = x3;
        cz = z3;
        return true;
    };

    // Helper: try expanding a 2x2 room around (cx, cz) at given level
    auto tryExpand2x2Room = [&](int cx, int cz, int level, int zoneId) -> bool {
        int offsets[4][2] = { {0, 0}, {-1, 0}, {0, -1}, {-1, -1} };
        std::shuffle(std::begin(offsets), std::end(offsets), rng);
        for (auto& off : offsets) {
            int bx = cx + off[0];
            int bz = cz + off[1];
            bool ok = true;
            for (int dx = 0; dx < 2 && ok; ++dx) {
                for (int dz = 0; dz < 2 && ok; ++dz) {
                    int x = bx + dx, z = bz + dz;
                    if (x == cx && z == cz) continue;
                    if (!canPlace(x, z)) ok = false;
                }
            }
            if (ok) {
                for (int dx = 0; dx < 2; ++dx) {
                    for (int dz = 0; dz < 2; ++dz) {
                        setFlat(bx + dx, bz + dz, level, zoneId, CellType::ROOM);
                    }
                }
                return true;
            }
        }
        return false;
    };

    // 1. Spawn Lobby (2x2 room near center)
    int center = GRID_SIZE / 2; // 11
    for (int dx = 0; dx < 2; ++dx) {
        for (int dz = 0; dz < 2; ++dz) {
            setFlat(center - 1 + dx, center - 1 + dz, 0, 0, CellType::ROOM);
        }
    }
    spawnGX = center - 1;
    spawnGZ = center;

    // 4 exits from the 2x2 spawn lobby:
    struct Anchor { int gx, gz, dir; };
    std::vector<Anchor> lobbyExits = {
        { center - 1, center - 1, DIR_NORTH },
        { center,     center - 1, DIR_EAST  },
        { center,     center,     DIR_SOUTH },
        { center - 1, center,     DIR_WEST  }
    };
    std::shuffle(lobbyExits.begin(), lobbyExits.end(), rng);

    // Pick initial spawn facing the first exit corridor
    spawnYaw = dirToYawDeg(lobbyExits[0].dir);
    glm::vec2 spXZ = cellCenterXZ(spawnGX, spawnGZ);
    spawnPos = glm::vec3(spXZ.x, EYE_HEIGHT, spXZ.y);

    // 2. Wing A: Main corridor -> Turn -> DOWNWARD RAMP (0 -> -1) -> Sunken damp wing with turns, branch, and pillar room
    {
        int cx = lobbyExits[0].gx;
        int cz = lobbyExits[0].gz;
        int d = lobbyExits[0].dir;
        int len1 = 2 + (rng() % 2);
        if (carveRun(cx, cz, d, len1, 0, 1) < 2) return false;

        int turnDirs[2] = { leftDir(d), rightDir(d) };
        if (rng() & 1) std::swap(turnDirs[0], turnDirs[1]);

        bool placedRamp = false;
        int chosenD = turnDirs[0];
        for (int td : turnDirs) {
            int tx = cx, tz = cz;
            // Try placing ramp directly or after 1 flat cell
            if (carveRampAndLanding(tx, tz, td, 0, -1, 2, 3)) {
                cx = tx; cz = tz; chosenD = td; placedRamp = true; break;
            }
        }
        if (!placedRamp) {
            // Try straight ahead
            int tx = cx, tz = cz;
            if (carveRampAndLanding(tx, tz, d, 0, -1, 2, 3)) {
                cx = tx; cz = tz; chosenD = d; placedRamp = true;
            }
        }
        if (!placedRamp) return false;

        // Sunken level corridor & branch network
        int lx = cx, lz = cz;
        int sLen = 2 + (rng() % 2);
        carveRun(lx, lz, chosenD, sLen, -1, 3);
        tryExpand2x2Room(lx, lz, -1, 3);

        // Branch 1 from landing or room (left/right turn)
        int b1Dir = leftDir(chosenD);
        int b2Dir = rightDir(chosenD);
        int bx = lx, bz = lz;
        if (carveRun(bx, bz, b1Dir, 3, -1, 3) >= 2) {
            int tDir = (rng() & 1) ? chosenD : oppDir(chosenD);
            carveRun(bx, bz, tDir, 2 + (rng() % 2), -1, 3);
        }
        int bx2 = cx, bz2 = cz;
        if (carveRun(bx2, bz2, b2Dir, 3, -1, 3) >= 1) {
            int tDir = (rng() & 1) ? chosenD : oppDir(chosenD);
            carveRun(bx2, bz2, tDir, 2 + (rng() % 2), -1, 6);
        }
    }

    // 3. Wing B: Main corridor -> Turn -> UPWARD RAMP (0 -> +1) -> Upper mezzanine wing with turns & branch
    {
        int cx = lobbyExits[1].gx;
        int cz = lobbyExits[1].gz;
        int d = lobbyExits[1].dir;
        int len1 = 2 + (rng() % 2);
        if (carveRun(cx, cz, d, len1, 0, 1) < 2) return false;

        int turnDirs[2] = { leftDir(d), rightDir(d) };
        if (rng() & 1) std::swap(turnDirs[0], turnDirs[1]);

        bool placedRamp = false;
        int chosenD = turnDirs[0];
        for (int td : turnDirs) {
            int tx = cx, tz = cz;
            if (carveRampAndLanding(tx, tz, td, 0, +1, 4, 5)) {
                cx = tx; cz = tz; chosenD = td; placedRamp = true; break;
            }
        }
        if (!placedRamp) {
            int tx = cx, tz = cz;
            if (carveRampAndLanding(tx, tz, d, 0, +1, 4, 5)) {
                cx = tx; cz = tz; chosenD = d; placedRamp = true;
            }
        }
        if (!placedRamp) return false;

        int ux = cx, uz = cz;
        carveRun(ux, uz, chosenD, 2 + (rng() % 2), +1, 5);
        tryExpand2x2Room(ux, uz, +1, 5);

        int b1Dir = leftDir(chosenD);
        int b2Dir = rightDir(chosenD);
        int bx = ux, bz = uz;
        if (carveRun(bx, bz, b1Dir, 3, +1, 5) >= 1) {
            carveRun(bx, bz, oppDir(chosenD), 2 + (rng() % 2), +1, 6);
        }
        int bx2 = cx, bz2 = cz;
        carveRun(bx2, bz2, b2Dir, 2 + (rng() % 2), +1, 5);
    }

    // 4. Wing C & D: Main-level winding corridors, T-branches, and anomaly alcoves
    for (int w = 2; w < 4; ++w) {
        int cx = lobbyExits[w].gx;
        int cz = lobbyExits[w].gz;
        int d = lobbyExits[w].dir;

        int segments = 3 + (rng() % 2);
        std::vector<std::pair<int, int>> branchCandidates;
        for (int seg = 0; seg < segments; ++seg) {
            int len = 2 + (rng() % 3);
            int c = carveRun(cx, cz, d, len, 0, 1);
            if (c == 0) break;
            branchCandidates.push_back({ cx, cz });
            int td[2] = { leftDir(d), rightDir(d) };
            if (rng() & 1) std::swap(td[0], td[1]);
            // Pick a turn direction with open space
            if (canPlace(cx + DX[td[0]], cz + DZ[td[0]])) {
                d = td[0];
            } else if (canPlace(cx + DX[td[1]], cz + DZ[td[1]])) {
                d = td[1];
            } else {
                break;
            }
        }
        if (w == 2) {
            tryExpand2x2Room(cx, cz, 0, 1);
        }

        // Sprout 1-2 extra branches off main-level corridors for richer exploration
        for (auto& pt : branchCandidates) {
            int dirs[4] = { DIR_NORTH, DIR_EAST, DIR_SOUTH, DIR_WEST };
            std::shuffle(std::begin(dirs), std::end(dirs), rng);
            for (int bd : dirs) {
                int bx = pt.first, bz = pt.second;
                if (canPlace(bx + DX[bd], bz + DZ[bd])) {
                    if (carveRun(bx, bz, bd, 2 + (rng() % 2), 0, (w == 3 ? 6 : 1)) >= 2) {
                        int td = (rng() & 1) ? leftDir(bd) : rightDir(bd);
                        carveRun(bx, bz, td, 2, 0, 1);
                    }
                    break;
                }
            }
        }
    }

    populateLightsAndDetails(seed ^ 0x9E3779B9u);
    return validateAndComputeStats();
}

void BackroomsMap::populateLightsAndDetails(unsigned int seed) {
    std::mt19937 rng(seed);

    // 1. Place ceiling fluorescent lights with good coverage + intentional moody dark/flickering spots
    int deadCount = 0;
    int flickerCount = 0;
    std::vector<std::pair<int, int>> deadEndCells;
    std::vector<std::pair<int, int>> roomCells;

    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            Cell& c = at(gx, gz);

            int openDeg = 0;
            for (int d = 0; d < 4; ++d) {
                if (isOpenEdge(gx, gz, d)) openDeg++;
            }
            if (openDeg == 1 && c.type == CellType::FLAT) {
                deadEndCells.push_back({ gx, gz });
            }
            if (c.type == CellType::ROOM && c.zoneId != 0) {
                roomCells.push_back({ gx, gz });
            }

            // Wet puddles mostly in sunken level (-1) and occasional damp corridors
            if (c.type != CellType::RAMP) {
                if (c.level == -1 && (rng() % 100) < 55) {
                    c.hasPuddle = true;
                } else if (c.level == 0 && c.zoneId != 0 && (rng() % 100) < 12) {
                    c.hasPuddle = true;
                }
            }

            bool placeLight = false;
            if (c.zoneId == 0) {
                // Spawn lobby: 2 lights diagonally so spawn is clearly lit
                placeLight = ((gx + gz) % 2 == 0);
            } else if (c.type == CellType::RAMP) {
                // One fixture on the upper/lower half of each ramp
                placeLight = ((gx + gz) % 2 == 0);
            } else if (c.type == CellType::ROOM) {
                placeLight = ((gx + gz) % 2 == 0);
            } else {
                // Corridors: checkerboard-ish spacing (~every 2 cells) + always light branch intersections
                placeLight = (openDeg >= 3) || ((gx + gz) % 2 == 0 && (rng() % 100) < 75);
            }

            if (placeLight) {
                c.hasLight = true;
                int mode = 0;
                if (c.zoneId != 0 && c.type != CellType::RAMP) {
                    int r = rng() % 100;
                    if (c.level == -1 && r < 22 && deadCount < 3) {
                        mode = 2; // broken/dead fluorescent panel (eerie dim corridor!)
                        deadCount++;
                    } else if (r < 34 && flickerCount < 6) {
                        mode = 1; // subtle slow aging-ballast dimming
                        flickerCount++;
                    }
                }
                c.lightMode = mode;

                glm::vec2 center = cellCenterXZ(gx, gz);
                float ceilY = getCeilingHeight(center.x, center.y);

                LightSource ls;
                ls.position = glm::vec3(center.x, ceilY - 0.14f, center.y);
                // Slightly cooler damp-green tint in sunken level, classic sickly yellow-white elsewhere
                if (c.level == -1) {
                    ls.color = glm::vec3(0.84f, 0.94f, 0.78f);
                    ls.intensity = 1.15f;
                } else if (c.level == +1) {
                    ls.color = glm::vec3(1.00f, 0.93f, 0.74f);
                    ls.intensity = 1.25f;
                } else {
                    ls.color = glm::vec3(0.98f, 0.95f, 0.78f);
                    ls.intensity = 1.30f;
                }
                if (mode == 2) {
                    ls.intensity = 0.0f;
                }
                ls.mode = mode;
                ls.phase = static_cast<float>(rng() % 628) * 0.01f;
                ls.gx = gx;
                ls.gz = gz;
                lights.push_back(ls);
            }
        }
    }

    // Guarantee at least 1 broken/dead fluorescent panel on every random seed for low-horror lighting contrast
    if (deadCount == 0) {
        for (auto& ls : lights) {
            if (ls.mode != 3 && at(ls.gx, ls.gz).zoneId != 0 && at(ls.gx, ls.gz).type != CellType::RAMP) {
                ls.mode = 2;
                ls.intensity = 0.0f;
                at(ls.gx, ls.gz).lightMode = 2;
                deadCount++;
                break;
            }
        }
    }

    // 2. Place procedural props in rooms (pillars) and dead-ends (lonely chairs, desks, crates)
    // Never place props in spawn cell or ramps or narrow through-corridors
    std::set<std::pair<int, int>> usedPropCells;
    for (auto& rc : roomCells) {
        int gx = rc.first, gz = rc.second;
        if (usedPropCells.count({ gx, gz })) continue;
        // Put 1 structural pillar per non-spawn room (preferring a cell without a ceiling light right above it)
        if (at(gx, gz).hasLight) continue;
        bool neighborHasProp = false;
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                if (usedPropCells.count({ gx + dx, gz + dz })) neighborHasProp = true;
            }
        }
        if (neighborHasProp) continue;

        Cell& c = at(gx, gz);
        c.propType = 1; // architectural pillar
        c.propYaw = 0.0f;
        usedPropCells.insert({ gx, gz });

        glm::vec2 ctr = cellCenterXZ(gx, gz);
        float halfP = 0.36f;
        propColliders.push_back({ ctr - glm::vec2(halfP), ctr + glm::vec2(halfP) });
    }

    std::shuffle(deadEndCells.begin(), deadEndCells.end(), rng);
    int propKindCycle = 2; // 2 = lone chair, 3 = abandoned desk, 4 = storage crates
    for (auto& dc : deadEndCells) {
        int gx = dc.first, gz = dc.second;
        if (gx == spawnGX && gz == spawnGZ) continue;
        Cell& c = at(gx, gz);
        if (c.type != CellType::FLAT) continue;

        c.propType = propKindCycle;
        // Face the open direction of the dead end
        int openD = DIR_NORTH;
        for (int d = 0; d < 4; ++d) {
            if (isOpenEdge(gx, gz, d)) { openD = d; break; }
        }
        c.propYaw = static_cast<float>(openD) * 1.5707963f + ((rng() % 40) - 20) * 0.01f;

        glm::vec2 ctr = cellCenterXZ(gx, gz);
        // Offset prop slightly toward the back wall of the dead-end so player has room to inspect it
        int backD = oppDir(openD);
        glm::vec2 offset = glm::vec2(static_cast<float>(DX[backD]), static_cast<float>(DZ[backD])) * 0.55f;
        glm::vec2 propCenter = ctr + offset;
        float halfBox = (c.propType == 3) ? 0.52f : 0.38f;
        propColliders.push_back({ propCenter - glm::vec2(halfBox), propCenter + glm::vec2(halfBox) });

        propKindCycle++;
        if (propKindCycle > 4) propKindCycle = 2;
    }

    // 3. Place Wall Features: Sealed Maintenance Doors, Ventilation Grilles, Glowing EXIT / Arrow Signs
    int doorCount = 0;
    int exitSignCount = 0;
    int ventCount = 0;

    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            const Cell& c = at(gx, gz);
            if (c.type == CellType::RAMP) continue;

            int openDeg = 0;
            int openDir = -1;
            for (int d = 0; d < 4; ++d) {
                if (isOpenEdge(gx, gz, d)) { openDeg++; openDir = d; }
            }

            // On dead-end back walls: sealed eerie maintenance door
            if (openDeg == 1 && doorCount < 5) {
                int backDir = oppDir(openDir);
                if (!isOpenEdge(gx, gz, backDir)) {
                    wallFeatures.push_back({ gx, gz, backDir, 1, static_cast<int>(rng() % 2) });
                    doorCount++;
                    continue;
                }
            }

            // At branch intersections / turns: glowing EXIT or directional arrow signs (uncanny/contradictory!)
            if ((openDeg >= 2 && c.zoneId != 0) && exitSignCount < 6 && (rng() % 100) < 30) {
                for (int d = 0; d < 4; ++d) {
                    if (!isOpenEdge(gx, gz, d)) {
                        int variant = exitSignCount % 3; // 0 = EXIT (green), 1 = Arrow L (green), 2 = EXIT (dim red)
                        wallFeatures.push_back({ gx, gz, d, 3, variant });
                        exitSignCount++;

                        // Add subtle accent glow light right in front of the EXIT sign!
                        glm::vec2 ctr = cellCenterXZ(gx, gz);
                        float floorY = static_cast<float>(c.level) * LEVEL_STEP;
                        glm::vec3 signPos(
                            ctr.x + static_cast<float>(DX[d]) * (CELL_SIZE * 0.5f - 0.18f),
                            floorY + CEIL_HEIGHT - 0.45f,
                            ctr.y + static_cast<float>(DZ[d]) * (CELL_SIZE * 0.5f - 0.18f)
                        );
                        LightSource accent;
                        accent.position = signPos;
                        accent.color = (variant == 2) ? glm::vec3(0.95f, 0.22f, 0.18f) : glm::vec3(0.22f, 0.95f, 0.48f);
                        accent.intensity = 0.38f;
                        accent.mode = 3;
                        accent.phase = static_cast<float>(exitSignCount);
                        accent.gx = gx;
                        accent.gz = gz;
                        lights.push_back(accent);
                        break;
                    }
                }
            } else if (ventCount < 12 && (rng() % 100) < 22) {
                for (int d = 0; d < 4; ++d) {
                    if (!isOpenEdge(gx, gz, d)) {
                        wallFeatures.push_back({ gx, gz, d, 2, 0 });
                        ventCount++;
                        break;
                    }
                }
            }
        }
    }
}

bool BackroomsMap::validateAndComputeStats() {
    stats = MapStats{};

    int totalWalkable = 0;
    int rampCellsDown = 0;
    int rampCellsUp = 0;
    int rooms = 0;
    int turns = 0;
    int branches = 0;

    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            totalWalkable++;
            const Cell& c = at(gx, gz);
            if (c.type == CellType::ROOM) rooms++;
            if (c.type == CellType::RAMP) {
                if (c.zoneId == 2) rampCellsDown++;
                else rampCellsUp++;
            }

            bool openN = isOpenEdge(gx, gz, DIR_NORTH);
            bool openE = isOpenEdge(gx, gz, DIR_EAST);
            bool openS = isOpenEdge(gx, gz, DIR_SOUTH);
            bool openW = isOpenEdge(gx, gz, DIR_WEST);
            int deg = (openN ? 1 : 0) + (openE ? 1 : 0) + (openS ? 1 : 0) + (openW ? 1 : 0);

            if (deg >= 3 && c.type != CellType::ROOM) branches++;
            if (deg == 2 && !((openN && openS) || (openE && openW))) turns++;
        }
    }

    // Count distinct maximal straight corridor segments (horizontal & vertical runs of length >= 2)
    int corridors = 0;
    // Horizontal runs
    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        int run = 0;
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (isWalkable(gx, gz)) {
                if (run == 0) run = 1;
                if (isOpenEdge(gx, gz, DIR_EAST)) {
                    run++;
                } else {
                    if (run >= 2) corridors++;
                    run = 0;
                }
            } else {
                if (run >= 2) corridors++;
                run = 0;
            }
        }
        if (run >= 2) corridors++;
    }
    // Vertical runs
    for (int gx = 0; gx < GRID_SIZE; ++gx) {
        int run = 0;
        for (int gz = 0; gz < GRID_SIZE; ++gz) {
            if (isWalkable(gx, gz)) {
                if (run == 0) run = 1;
                if (isOpenEdge(gx, gz, DIR_SOUTH)) {
                    run++;
                } else {
                    if (run >= 2) corridors++;
                    run = 0;
                }
            } else {
                if (run >= 2) corridors++;
                run = 0;
            }
        }
        if (run >= 2) corridors++;
    }

    // BFS reachability verification from spawn cell
    std::vector<bool> visited(GRID_SIZE * GRID_SIZE, false);
    std::queue<std::pair<int, int>> q;
    if (isWalkable(spawnGX, spawnGZ)) {
        visited[static_cast<size_t>(spawnGZ) * GRID_SIZE + spawnGX] = true;
        q.push({ spawnGX, spawnGZ });
    }
    int reached = 0;
    while (!q.empty()) {
        auto cur = q.front();
        q.pop();
        reached++;
        for (int d = 0; d < 4; ++d) {
            if (!isOpenEdge(cur.first, cur.second, d)) continue;
            int nx = cur.first + DX[d];
            int nz = cur.second + DZ[d];
            size_t idx = static_cast<size_t>(nz) * GRID_SIZE + nx;
            if (!visited[idx]) {
                visited[idx] = true;
                q.push({ nx, nz });
            }
        }
    }

    int activeLights = 0;
    for (const auto& l : lights) {
        if (l.intensity > 0.05f && l.mode != 3) activeLights++;
    }

    stats.walkableCells = totalWalkable;
    stats.corridorCount = corridors;
    stats.turnCount = turns;
    stats.branchCount = branches;
    stats.downRampCount = rampCellsDown / 2;
    stats.upRampCount = rampCellsUp / 2;
    stats.roomCount = rooms / 4;
    stats.lightCount = activeLights;
    stats.connected = (reached == totalWalkable && totalWalkable > 0);

    // Enforce ALL requirements from the assignment strictly
    if (!stats.connected) return false;
    if (stats.corridorCount < 8) return false;
    if (stats.turnCount < 4) return false;
    if (stats.branchCount < 2) return false;
    if (stats.downRampCount < 1) return false;
    if (stats.upRampCount < 1) return false;
    if (stats.lightCount < 6) return false;
    return true;
}

glm::vec2 BackroomsMap::resolveCollision(glm::vec2 oldPos, glm::vec2 desiredPos, float radius) const {
    glm::vec2 pos = desiredPos;

    // 4 relaxation iterations ensure smooth corner sliding and zero wall/prop penetration
    for (int iter = 0; iter < 4; ++iter) {
        int cgx, cgz;
        worldToGrid(pos.x, pos.y, cgx, cgz);

        // 1. Circle vs closed wall segments of nearby walkable cells
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                int gx = cgx + dx;
                int gz = cgz + dz;
                if (!isWalkable(gx, gz)) continue;

                float x0 = static_cast<float>(gx) * CELL_SIZE;
                float x1 = x0 + CELL_SIZE;
                float z0 = static_cast<float>(gz) * CELL_SIZE;
                float z1 = z0 + CELL_SIZE;

                struct WallSeg { int dir; glm::vec2 a; glm::vec2 b; glm::vec2 inward; };
                WallSeg segs[4] = {
                    { DIR_NORTH, {x0, z0}, {x1, z0}, { 0.0f,  1.0f} },
                    { DIR_EAST,  {x1, z0}, {x1, z1}, {-1.0f,  0.0f} },
                    { DIR_SOUTH, {x0, z1}, {x1, z1}, { 0.0f, -1.0f} },
                    { DIR_WEST,  {x0, z0}, {x0, z1}, { 1.0f,  0.0f} }
                };

                for (const auto& s : segs) {
                    if (isOpenEdge(gx, gz, s.dir)) continue;
                    glm::vec2 closest = closestPointOnSegment(pos, s.a, s.b);
                    glm::vec2 diff = pos - closest;
                    float dist2 = glm::dot(diff, diff);
                    if (dist2 < radius * radius) {
                        float dist = std::sqrt(dist2);
                        if (dist > 1e-5f) {
                            // Push strictly out from the closest point on the wall segment
                            pos = closest + (diff / dist) * radius;
                        } else {
                            pos = closest + s.inward * radius;
                        }
                    }
                }
            }
        }

        // 2. Circle vs solid interior prop / pillar AABBs
        for (const auto& box : propColliders) {
            glm::vec2 closest(
                glm::clamp(pos.x, box.minXZ.x, box.maxXZ.x),
                glm::clamp(pos.y, box.minXZ.y, box.maxXZ.y)
            );
            glm::vec2 diff = pos - closest;
            float dist2 = glm::dot(diff, diff);
            if (dist2 < radius * radius) {
                float dist = std::sqrt(dist2);
                if (dist > 1e-5f) {
                    pos = closest + (diff / dist) * radius;
                } else {
                    // Fallback: push along least-penetration axis
                    float leftPen   = std::fabs(pos.x - box.minXZ.x);
                    float rightPen  = std::fabs(box.maxXZ.x - pos.x);
                    float topPen    = std::fabs(pos.y - box.minXZ.y);
                    float bottomPen = std::fabs(box.maxXZ.y - pos.y);
                    float m = std::min({ leftPen, rightPen, topPen, bottomPen });
                    if (m == leftPen)        pos.x = box.minXZ.x - radius;
                    else if (m == rightPen)  pos.x = box.maxXZ.x + radius;
                    else if (m == topPen)    pos.y = box.minXZ.y - radius;
                    else                     pos.y = box.maxXZ.y + radius;
                }
            }
        }
    }

    // Final safety guarantee: never leave walkable space or cross a closed edge
    int ngX, ngZ, ogX, ogZ;
    worldToGrid(pos.x, pos.y, ngX, ngZ);
    worldToGrid(oldPos.x, oldPos.y, ogX, ogZ);
    if (!isWalkable(ngX, ngZ)) {
        return oldPos;
    }
    if ((ngX != ogX || ngZ != ogZ) && std::abs(ngX - ogX) + std::abs(ngZ - ogZ) == 1) {
        int moveDir = -1;
        for (int d = 0; d < 4; ++d) {
            if (ogX + DX[d] == ngX && ogZ + DZ[d] == ngZ) { moveDir = d; break; }
        }
        if (moveDir != -1 && !isOpenEdge(ogX, ogZ, moveDir)) {
            return oldPos;
        }
    }
    return pos;
}

std::vector<Viewpoint> BackroomsMap::computeShowcaseViewpoints() const {
    std::vector<Viewpoint> vps;

    auto lookAtDir = [&](int gx, int gz, int dir, float pitch, const std::string& file, const std::string& title, bool flash) {
        glm::vec2 ctr = cellCenterXZ(gx, gz);
        // Back up slightly in cell so view frames walls/ceiling cleanly
        glm::vec2 offset = glm::vec2(static_cast<float>(DX[oppDir(dir)]), static_cast<float>(DZ[oppDir(dir)])) * 0.75f;
        glm::vec2 p = resolveCollision(ctr, ctr + offset, PLAYER_RADIUS + 0.1f);
        float y = getFloorHeight(p.x, p.y) + EYE_HEIGHT;
        vps.push_back({ file, title, glm::vec3(p.x, y, p.y), dirToYawDeg(dir), pitch, flash });
    };

    // 1. Spawn lobby looking down the main starting corridor
    {
        int bestDir = DIR_NORTH;
        for (int d = 0; d < 4; ++d) {
            if (isOpenEdge(spawnGX, spawnGZ, d)) {
                int nx = spawnGX + DX[d], nz = spawnGZ + DZ[d];
                if (at(nx, nz).zoneId != 0) { bestDir = d; break; }
            }
        }
        glm::vec2 ctr = cellCenterXZ(spawnGX, spawnGZ);
        vps.push_back({
            "01_spawn_lobby.png",
            "Spawn Lobby & Main Corridor",
            glm::vec3(ctr.x, getFloorHeight(ctr.x, ctr.y) + EYE_HEIGHT, ctr.y),
            dirToYawDeg(bestDir) + 12.0f, -3.0f, false
        });
    }

    // 2. Downward Ramp viewpoint (standing right before the downward ramp looking down!)
    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        bool found = false;
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            const Cell& c = at(gx, gz);
            if (c.type == CellType::RAMP && c.zoneId == 2 && std::fabs(c.rampY1 - 0.0f) < 0.05f) {
                int downDir = oppDir(c.rampDir);
                int prevX = gx + DX[c.rampDir];
                int prevZ = gz + DZ[c.rampDir];
                if (isWalkable(prevX, prevZ)) {
                    lookAtDir(prevX, prevZ, downDir, -11.0f, "02_downward_ramp.png", "Downward Ramp to Sunken Level", false);
                    found = true;
                    break;
                }
            }
        }
        if (found) break;
    }

    // 3. Sunken Damp Pillar Hall (Level -1 with puddles and cool greenish lighting)
    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        bool found = false;
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            const Cell& c = at(gx, gz);
            if (c.level == -1 && c.type == CellType::ROOM && c.propType == 0) {
                // Aim toward a neighbor cell that has the pillar or open room
                int aimDir = DIR_NORTH;
                for (int d = 0; d < 4; ++d) {
                    int nx = gx + DX[d], nz = gz + DZ[d];
                    if (isOpenEdge(gx, gz, d) && at(nx, nz).propType == 1) { aimDir = d; break; }
                    if (isOpenEdge(gx, gz, d)) aimDir = d;
                }
                lookAtDir(gx, gz, aimDir, -6.0f, "03_sunken_damp_hall.png", "Sunken Damp Pillar Hall (-1)", false);
                found = true;
                break;
            }
        }
        if (found) break;
    }

    // 4. Upward Ramp viewpoint (looking up toward the upper mezzanine)
    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        bool found = false;
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            const Cell& c = at(gx, gz);
            if (c.type == CellType::RAMP && c.zoneId == 4 && std::fabs(c.rampY0 - 0.0f) < 0.05f) {
                int upDir = c.rampDir;
                int prevX = gx + DX[oppDir(upDir)];
                int prevZ = gz + DZ[oppDir(upDir)];
                if (isWalkable(prevX, prevZ)) {
                    lookAtDir(prevX, prevZ, upDir, 8.0f, "04_upward_ramp.png", "Upward Ramp to Mezzanine", false);
                    found = true;
                    break;
                }
            }
        }
        if (found) break;
    }

    // 5. Main-level Branching Corridor / EXIT Sign (distinct from sunken dead-light zone!)
    {
        bool found = false;
        for (const auto& wf : wallFeatures) {
            if (wf.kind == 3 && at(wf.gx, wf.gz).level == 0) {
                for (int d = 0; d < 4; ++d) {
                    if (isOpenEdge(wf.gx, wf.gz, d)) {
                        int sx = wf.gx + DX[d];
                        int sz = wf.gz + DZ[d];
                        if (at(sx, sz).type != CellType::RAMP) {
                            lookAtDir(sx, sz, oppDir(d), 2.0f, "05_branch_exit_sign.png", "Main Branching Corridor & EXIT Sign", false);
                            found = true;
                            break;
                        }
                    }
                }
                if (found) break;
            }
        }
        if (!found) {
            for (const auto& wf : wallFeatures) {
                if (wf.kind == 3) {
                    for (int d = 0; d < 4; ++d) {
                        if (isOpenEdge(wf.gx, wf.gz, d)) {
                            int sx = wf.gx + DX[d];
                            int sz = wf.gz + DZ[d];
                            if (at(sx, sz).type != CellType::RAMP) {
                                lookAtDir(sx, sz, oppDir(d), 2.0f, "05_branch_exit_sign.png", "Branching Corridor & EXIT Sign", false);
                                found = true;
                                break;
                            }
                        }
                    }
                    if (found) break;
                }
            }
        }
    }

    // 6. Dark / Dead-Light Corridor explored with Handheld Flashlight ON
    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        bool found = false;
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            const Cell& c = at(gx, gz);
            if (c.hasLight && c.lightMode == 2) {
                for (int d = 0; d < 4; ++d) {
                    if (isOpenEdge(gx, gz, d)) {
                        int sx = gx + DX[d];
                        int sz = gz + DZ[d];
                        if (at(sx, sz).type != CellType::RAMP) {
                            lookAtDir(sx, sz, oppDir(d), -4.0f, "06_dark_zone_flashlight.png", "Dead-Light Shadow Zone with Flashlight", true);
                            found = true;
                            break;
                        }
                    }
                }
            }
            if (found) break;
        }
        if (found) break;
    }

    // 7. Anomaly Dead-End with Lone Prop & Sealed Maintenance Door
    for (const auto& wf : wallFeatures) {
        if (wf.kind == 1) {
            int openD = oppDir(wf.dir);
            if (isOpenEdge(wf.gx, wf.gz, openD)) {
                int sx = wf.gx + DX[openD];
                int sz = wf.gz + DZ[openD];
                if (at(sx, sz).type != CellType::RAMP) {
                    lookAtDir(sx, sz, wf.dir, -5.0f, "07_sealed_door_anomaly.png", "Sealed Maintenance Door & Abandoned Prop", false);
                    break;
                }
            }
        }
    }

    // 8. Upper Mezzanine Hall (+1) looking down the upper corridor or toward pillar
    for (int gz = 0; gz < GRID_SIZE; ++gz) {
        bool found = false;
        for (int gx = 0; gx < GRID_SIZE; ++gx) {
            if (!isWalkable(gx, gz)) continue;
            const Cell& c = at(gx, gz);
            if (c.level == +1 && c.type == CellType::ROOM && c.propType == 0) {
                int aimDir = DIR_NORTH;
                for (int d = 0; d < 4; ++d) {
                    if (isOpenEdge(gx, gz, d)) {
                        int nx = gx + DX[d], nz = gz + DZ[d];
                        if (at(nx, nz).propType == 1) { aimDir = d; break; }
                        aimDir = d;
                    }
                }
                lookAtDir(gx, gz, aimDir, -4.0f, "08_upper_mezzanine.png", "Upper Mezzanine Wing (+1)", false);
                found = true;
                break;
            }
        }
        if (found) break;
    }

    return vps;
}
