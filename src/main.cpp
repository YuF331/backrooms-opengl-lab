#include <glad/glad.h>
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#undef APIENTRY
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <imm.h>
#endif
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Camera.h"
#include "Shader.h"
#include "BackroomsMap.h"
#include "MeshBuilder.h"
#include "MinimapRenderer.h"
#include "ScreenshotUtil.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int gWidth = 1280;
static int gHeight = 720;

static Camera gCamera(glm::vec3(0.0f, BackroomsMap::EYE_HEIGHT, 0.0f));
static bool gFirstMouse = true;
static float gLastX = 640.0f;
static float gLastY = 360.0f;
static bool gMouseCaptured = true;
static bool gFlashlightOn = false;
static bool gVHSMode = true;
static bool gRequestRegen = false;
static bool gRequestScreenshot = false;
static bool gRequestJump = false;
static int gManualShotIndex = 1;

static void disableWindowIME(GLFWwindow* window) {
#ifdef _WIN32
    HWND hwnd = glfwGetWin32Window(window);
    if (hwnd) {
        ImmAssociateContext(hwnd, nullptr);
        ImmAssociateContextEx(hwnd, nullptr, 0);
    }
#else
    (void)window;
#endif
}

static void windowFocusCallback(GLFWwindow* window, int focused) {
    if (focused == GLFW_TRUE) {
        disableWindowIME(window);
    }
}

static GLuint gFBO = 0;
static GLuint gColorTex = 0;
static GLuint gRBO = 0;

static void createOrResizeFBO(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (gFBO) {
        glDeleteFramebuffers(1, &gFBO);
        glDeleteTextures(1, &gColorTex);
        glDeleteRenderbuffers(1, &gRBO);
    }
    glGenFramebuffers(1, &gFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, gFBO);

    glGenTextures(1, &gColorTex);
    glBindTexture(GL_TEXTURE_2D, gColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, w, h, 0, GL_RGB, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gColorTex, 0);

    glGenRenderbuffers(1, &gRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, gRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, gRBO);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[FBO] Framebuffer is not complete!" << std::endl;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void framebufferSizeCallback(GLFWwindow* /*window*/, int width, int height) {
    if (width <= 0 || height <= 0) return;
    gWidth = width;
    gHeight = height;
    glViewport(0, 0, width, height);
    createOrResizeFBO(width, height);
}

static void mouseCallback(GLFWwindow* /*window*/, double xposIn, double yposIn) {
    if (!gMouseCaptured) return;
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (gFirstMouse) {
        gLastX = xpos;
        gLastY = ypos;
        gFirstMouse = false;
    }
    float xoffset = xpos - gLastX;
    float yoffset = gLastY - ypos;
    gLastX = xpos;
    gLastY = ypos;

    gCamera.ProcessMouseMovement(xoffset, yoffset);
}

static void scrollCallback(GLFWwindow* /*window*/, double /*xoffset*/, double yoffset) {
    gCamera.ProcessMouseScroll(static_cast<float>(yoffset));
}

static void keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window, true);
    } else if (key == GLFW_KEY_F) {
        gFlashlightOn = !gFlashlightOn;
    } else if (key == GLFW_KEY_V) {
        gVHSMode = !gVHSMode;
    } else if (key == GLFW_KEY_R) {
        gRequestRegen = true;
    } else if (key == GLFW_KEY_F2) {
        gRequestScreenshot = true;
    } else if (key == GLFW_KEY_SPACE) {
        gRequestJump = true;
    } else if (key == GLFW_KEY_TAB) {
        gMouseCaptured = !gMouseCaptured;
        glfwSetInputMode(window, GLFW_CURSOR, gMouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        gFirstMouse = true;
    }
}

static std::string resolveShaderDir(const char* argv0) {
    std::error_code ec;
    std::vector<fs::path> candidates;
    candidates.push_back(fs::path("shaders"));
    fs::path cwd = fs::current_path(ec);
    if (!ec) {
        candidates.push_back(cwd / "shaders");
    }
    if (argv0 && argv0[0] != '\0') {
        fs::path exeDir = fs::path(argv0).parent_path();
        if (!exeDir.empty()) {
            candidates.push_back(exeDir / "shaders");
            candidates.push_back(exeDir.parent_path() / "shaders");
            candidates.push_back(exeDir.parent_path().parent_path() / "shaders");
        }
    }
    for (const auto& p : candidates) {
        std::error_code ec1, ec2;
        if (fs::exists(p / "scene.vert", ec1) && fs::exists(p / "scene.frag", ec2)) {
            return p.string();
        }
    }
    return "shaders";
}

// Gentle, localized aging-ballast dimming function (STRICTLY no sudden bright flash!)
static float evaluateBallastFactor(int mode, float t, float phase) {
    if (mode == 2) return 0.0f;
    if (mode == 1) {
        float slowWave = 0.5f + 0.5f * std::sin(t * 2.1f + phase);
        float microDip = 0.5f + 0.5f * std::sin(t * 7.3f + phase * 2.7f);
        // Smoothly fluctuates between 0.52 and 0.94 (low-frequency, calm eerie hum)
        return 0.55f + 0.30f * slowWave + 0.10f * microDip;
    }
    return 1.0f;
}

static void uploadLights(const Shader& sceneShader, const BackroomsMap& map, const glm::vec3& camPos, float timeSec) {
    constexpr int MAX_SHADER_LIGHTS = 24;
    const auto& allLights = map.getLights();

    // Sort active lights by squared distance to player so closest 24 always illuminate the scene
    std::vector<std::pair<float, size_t>> ranked;
    ranked.reserve(allLights.size());
    for (size_t i = 0; i < allLights.size(); ++i) {
        if (allLights[i].intensity <= 0.01f) continue;
        glm::vec3 d = allLights[i].position - camPos;
        ranked.push_back({ glm::dot(d, d), i });
    }
    std::sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

    int count = static_cast<int>(std::min<size_t>(ranked.size(), MAX_SHADER_LIGHTS));
    sceneShader.setInt("uLightCount", count);

    for (int i = 0; i < count; ++i) {
        const LightSource& ls = allLights[ranked[i].second];
        float factor = evaluateBallastFactor(ls.mode, timeSec, ls.phase);
        std::string idx = "[" + std::to_string(i) + "]";
        sceneShader.setVec3("uLightPos" + idx, ls.position);
        sceneShader.setVec3("uLightColor" + idx, ls.color);
        sceneShader.setFloat("uLightIntensity" + idx, ls.intensity * factor);
        sceneShader.setInt("uLightType" + idx, ls.mode);
    }
}

static void renderFullFrame(const Shader& sceneShader,
                            const Shader& particleShader,
                            const Shader& volumetricShader,
                            const Shader& postShader,
                            const SceneMesh& mesh,
                            MinimapRenderer& minimap,
                            const BackroomsMap& map,
                            GLuint screenVAO,
                            float timeSec,
                            bool flashlightOn,
                            bool vhsMode,
                            float cameraRollDeg) {
    // 1. Render 3D world + volumetric fluorescent cones + dust motes into HDR offscreen FBO
    glBindFramebuffer(GL_FRAMEBUFFER, gFBO);
    glViewport(0, 0, gWidth, gHeight);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Murky damp-yellowish-grey fog color (slightly cooler & darker in sunken level)
    float sunkenBlend = glm::clamp((-gCamera.Position.y) / BackroomsMap::LEVEL_STEP, 0.0f, 1.0f);
    glm::vec3 fogColor = glm::mix(glm::vec3(0.068f, 0.065f, 0.040f), glm::vec3(0.036f, 0.052f, 0.044f), sunkenBlend);
    float fogDensity = glm::mix(0.086f, 0.108f, sunkenBlend);

    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 view = glm::rotate(glm::mat4(1.0f), glm::radians(cameraRollDeg), glm::vec3(0.0f, 0.0f, 1.0f))
                     * gCamera.GetViewMatrix();
    glm::mat4 projection = glm::perspective(glm::radians(gCamera.Zoom),
                                            static_cast<float>(gWidth) / static_cast<float>(gHeight),
                                            0.08f, 90.0f);

    sceneShader.use();
    sceneShader.setMat4("uModel", glm::mat4(1.0f));
    sceneShader.setMat4("uView", view);
    sceneShader.setMat4("uProjection", projection);
    sceneShader.setVec3("uViewPos", gCamera.Position);
    sceneShader.setVec3("uViewFront", gCamera.Front);
    sceneShader.setFloat("uTime", timeSec);
    sceneShader.setVec3("uFogColor", fogColor);
    sceneShader.setFloat("uFogDensity", fogDensity);
    sceneShader.setBool("uFlashlightOn", flashlightOn);
    uploadLights(sceneShader, map, gCamera.Position, timeSec);

    mesh.drawWorld();

    // Soft additive volumetric fluorescent haze cones + drifting dust motes
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    volumetricShader.use();
    volumetricShader.setMat4("uView", view);
    volumetricShader.setMat4("uProjection", projection);
    volumetricShader.setVec3("uViewPos", gCamera.Position);
    volumetricShader.setFloat("uTime", timeSec);
    volumetricShader.setFloat("uFogDensity", fogDensity);
    mesh.drawVolumetrics();

    glEnable(GL_PROGRAM_POINT_SIZE);
    particleShader.use();
    particleShader.setMat4("uView", view);
    particleShader.setMat4("uProjection", projection);
    particleShader.setVec3("uViewPos", gCamera.Position);
    particleShader.setFloat("uTime", timeSec);
    particleShader.setFloat("uFogDensity", fogDensity);
    mesh.drawDust();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // 2. Post-processing pass to default framebuffer (HDR bloom + YIQ VHS smear + ACES tonemap + vignette + OSD)
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, gWidth, gHeight);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClear(GL_COLOR_BUFFER_BIT);

    postShader.use();
    postShader.setInt("uSceneTex", 0);
    postShader.setFloat("uTime", timeSec);
    postShader.setVec2("uResolution", glm::vec2(static_cast<float>(gWidth), static_cast<float>(gHeight)));
    postShader.setBool("uVHSMode", vhsMode);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gColorTex);

    glBindVertexArray(screenVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);

    // 3. Top-right orthographic minimap overlay
    minimap.render(gWidth, gHeight, map, gCamera.Position, gCamera.Front);
}

int main(int argc, char** argv) {
    bool useFixedSeed = false;
    unsigned int customSeed = 0;
    bool captureDemo = false;
    std::string captureOutDir = "docs/screenshots";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--seed" && i + 1 < argc) {
            useFixedSeed = true;
            customSeed = static_cast<unsigned int>(std::stoul(argv[++i]));
        } else if (arg == "--capture-demo") {
            captureDemo = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                captureOutDir = argv[++i];
            }
        }
    }

    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "Backrooms Level 0 - Loading...", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    std::cout << "[OpenGL] Renderer: " << glGetString(GL_RENDERER)
              << " | Version: " << glGetString(GL_VERSION) << std::endl;

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetWindowFocusCallback(window, windowFocusCallback);
    disableWindowIME(window);

    if (!captureDemo) {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }

    // Load all standalone external .vert/.frag shaders from disk
    std::string shaderDir = resolveShaderDir(argc > 0 ? argv[0] : nullptr);
    std::cout << "[Shaders] Loading external GLSL files from: " << shaderDir << std::endl;

    Shader sceneShader((shaderDir + "/scene.vert").c_str(), (shaderDir + "/scene.frag").c_str());
    Shader particleShader((shaderDir + "/particle.vert").c_str(), (shaderDir + "/particle.frag").c_str());
    Shader volumetricShader((shaderDir + "/volumetric.vert").c_str(), (shaderDir + "/volumetric.frag").c_str());
    Shader postShader((shaderDir + "/postprocess.vert").c_str(), (shaderDir + "/postprocess.frag").c_str());

    MinimapRenderer minimap;
    minimap.init(shaderDir + "/minimap.vert", shaderDir + "/minimap.frag");

    // Empty VAO for fullscreen post-process triangle (vertices generated in postprocess.vert via gl_VertexID)
    GLuint screenVAO = 0;
    glGenVertexArrays(1, &screenVAO);

    createOrResizeFBO(gWidth, gHeight);

    // True random seed on every startup (unless --seed explicitly supplied)
    auto nextRandomSeed = []() -> unsigned int {
        std::random_device rd;
        auto now = static_cast<unsigned int>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count() & 0xFFFFFFFFu
        );
        return rd() ^ now;
    };

    BackroomsMap map;
    SceneMesh mesh;

    auto rebuildWorld = [&](unsigned int seed) {
        map.generate(seed);
        mesh.buildFromMap(map, map.getStats().seed);
        minimap.rebuildMapGeometry(map);

        gCamera = Camera(map.getSpawnPosition(), glm::vec3(0.0f, 1.0f, 0.0f), map.getSpawnYaw(), 0.0f);
        gCamera.MovementSpeed = 3.6f;
        gCamera.MouseSensitivity = 0.09f;
        gCamera.Zoom = 65.0f;
        gFirstMouse = true;
    };

    rebuildWorld(useFixedSeed ? customSeed : nextRandomSeed());

    // Automated multi-zone screenshot capture mode (for verifying rendering & report screenshots)
    if (captureDemo) {
        std::error_code ecDir;
        fs::create_directories(captureOutDir, ecDir);
        auto viewpoints = map.computeShowcaseViewpoints();
        std::cout << "[CaptureDemo] Capturing " << viewpoints.size() << " showcase screenshots into " << captureOutDir << std::endl;
        float t = 3.5f;
        for (const auto& vp : viewpoints) {
            gCamera = Camera(vp.pos, glm::vec3(0.0f, 1.0f, 0.0f), vp.yaw, vp.pitch);
            gCamera.Zoom = 68.0f;

            // Update title bar as well
            std::ostringstream title;
            title << std::fixed << std::setprecision(2)
                  << "Backrooms Level 0 | " << vp.title
                  << " | Pos: (" << vp.pos.x << ", " << vp.pos.y << ", " << vp.pos.z << ")";
            glfwSetWindowTitle(window, title.str().c_str());

            // Render two frames so framebuffer & driver state are fully settled
            for (int f = 0; f < 2; ++f) {
                renderFullFrame(sceneShader, particleShader, volumetricShader, postShader, mesh, minimap, map, screenVAO, t, vp.flashlight, gVHSMode, 0.0f);
                glfwSwapBuffers(window);
                glfwPollEvents();
            }

            // Re-render final frame into backbuffer and read pixels before swap
            renderFullFrame(sceneShader, particleShader, volumetricShader, postShader, mesh, minimap, map, screenVAO, t, vp.flashlight, gVHSMode, 0.0f);
            glFinish();
            std::string outPath = (fs::path(captureOutDir) / vp.filename).string();
            ScreenshotUtil::saveFramebufferPNG(outPath, gWidth, gHeight);
            glfwSwapBuffers(window);
            t += 1.4f;
        }

        // Also run a quick collision & floor-continuity automated stress test across the generated map!
        int checks = 0;
        int failures = 0;
        for (int gz = 0; gz < BackroomsMap::GRID_SIZE; ++gz) {
            for (int gx = 0; gx < BackroomsMap::GRID_SIZE; ++gx) {
                if (!map.isWalkable(gx, gz)) continue;
                glm::vec2 ctr = map.cellCenterXZ(gx, gz);
                for (int d = 0; d < 4; ++d) {
                    if (map.isOpenEdge(gx, gz, d)) continue;
                    // Try walking straight through a closed wall
                    glm::vec2 desired = ctr + glm::vec2(static_cast<float>(BackroomsMap::DX[d]),
                                                        static_cast<float>(BackroomsMap::DZ[d])) * (BackroomsMap::CELL_SIZE * 0.65f);
                    glm::vec2 res = map.resolveCollision(ctr, desired, BackroomsMap::PLAYER_RADIUS);
                    int rgx, rgz;
                    map.worldToGrid(res.x, res.y, rgx, rgz);
                    checks++;
                    if (rgx != gx || rgz != gz) {
                        failures++;
                    }
                }
            }
        }
        std::cout << "[SelfTest] Wall collision boundary checks: " << checks
                  << " | Failures: " << failures << std::endl;

        glDeleteVertexArrays(1, &screenVAO);
        if (gFBO) {
            glDeleteFramebuffers(1, &gFBO);
            glDeleteTextures(1, &gColorTex);
            glDeleteRenderbuffers(1, &gRBO);
        }
        glfwTerminate();
        return failures == 0 ? 0 : 1;
    }

    // Interactive main loop
    double lastTime = glfwGetTime();
    double fpsTimer = lastTime;
    int frameCount = 0;
    float currentFPS = 60.0f;
    float walkCycle = 0.0f;

    float playerFeetY = map.getFloorHeight(gCamera.Position.x, gCamera.Position.z);
    float verticalVel = 0.0f;
    bool isGrounded = true;
    constexpr float GRAVITY = -15.5f;
    constexpr float JUMP_SPEED = 4.9f;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = static_cast<float>(now - lastTime);
        lastTime = now;
        dt = std::min(dt, 0.05f); // clamp dt to prevent tunneling on frame hitch

        if (gRequestRegen) {
            gRequestRegen = false;
            rebuildWorld(nextRandomSeed());
            playerFeetY = map.getFloorHeight(gCamera.Position.x, gCamera.Position.z);
            verticalVel = 0.0f;
            isGrounded = true;
            gRequestJump = false;
        }

        // First-person horizontal WASD movement projected onto XZ plane
        glm::vec3 flatFront = glm::vec3(gCamera.Front.x, 0.0f, gCamera.Front.z);
        if (glm::length(flatFront) > 1e-4f) flatFront = glm::normalize(flatFront);
        else flatFront = glm::vec3(0.0f, 0.0f, -1.0f);
        glm::vec3 flatRight = glm::normalize(glm::cross(flatFront, glm::vec3(0.0f, 1.0f, 0.0f)));

        glm::vec3 moveDir(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) moveDir += flatFront;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) moveDir -= flatFront;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) moveDir -= flatRight;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) moveDir += flatRight;

        bool isMoving = (glm::length(moveDir) > 1e-4f);
        if (isMoving) {
            moveDir = glm::normalize(moveDir);
            bool sprinting = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS);
            float speed = sprinting ? 5.2f : gCamera.MovementSpeed;

            glm::vec2 oldXZ(gCamera.Position.x, gCamera.Position.z);
            glm::vec2 desiredXZ = oldXZ + glm::vec2(moveDir.x, moveDir.z) * (speed * dt);
            glm::vec2 resolvedXZ = map.resolveCollision(oldXZ, desiredXZ, BackroomsMap::PLAYER_RADIUS);
            gCamera.Position.x = resolvedXZ.x;
            gCamera.Position.z = resolvedXZ.y;

            if (isGrounded) {
                walkCycle += dt * (sprinting ? 10.5f : 7.6f);
            }
        } else if (isGrounded) {
            // Subtle breathing idle sway
            walkCycle += dt * 1.4f;
        }

        // Vertical jump physics + continuous ramp ground tracking + strict ceiling clamp
        float floorY = map.getFloorHeight(gCamera.Position.x, gCamera.Position.z);
        float ceilY  = map.getCeilingHeight(gCamera.Position.x, gCamera.Position.z);
        float maxFeetY = ceilY - BackroomsMap::EYE_HEIGHT - 0.35f;

        if (gRequestJump) {
            gRequestJump = false;
            if (isGrounded) {
                verticalVel = JUMP_SPEED;
                isGrounded = false;
            }
        }

        if (isGrounded) {
            playerFeetY = floorY;
            verticalVel = 0.0f;
        } else {
            verticalVel += GRAVITY * dt;
            playerFeetY += verticalVel * dt;

            // Head-bump against ceiling (never clips through ceiling)
            if (playerFeetY > maxFeetY) {
                playerFeetY = maxFeetY;
                if (verticalVel > 0.0f) verticalVel = 0.0f;
            }
            // Landing on floor / ramp
            if (playerFeetY <= floorY) {
                playerFeetY = floorY;
                verticalVel = 0.0f;
                isGrounded = true;
            }
        }

        float bob = isGrounded
            ? (isMoving ? (std::sin(walkCycle) * 0.036f) : (std::sin(walkCycle) * 0.008f))
            : 0.0f;
        gCamera.Position.y = glm::clamp(playerFeetY + BackroomsMap::EYE_HEIGHT + bob,
                                        floorY + 0.5f,
                                        ceilY - 0.35f);

        float camRoll = isGrounded && isMoving ? (std::cos(walkCycle * 0.5f) * 0.55f) : 0.0f;

        renderFullFrame(sceneShader, particleShader, volumetricShader, postShader, mesh, minimap, map, screenVAO,
                        static_cast<float>(now), gFlashlightOn, gVHSMode, camRoll);

        if (gRequestScreenshot) {
            gRequestScreenshot = false;
            fs::create_directories("screenshots");
            std::ostringstream oss;
            oss << "screenshots/capture_" << std::setw(2) << std::setfill('0') << gManualShotIndex++ << ".png";
            ScreenshotUtil::saveFramebufferPNG(oss.str(), gWidth, gHeight);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        // Periodically refresh window title with FPS and camera coordinates (x, y, z)
        frameCount++;
        if (now - fpsTimer >= 0.25) {
            currentFPS = static_cast<float>(frameCount / (now - fpsTimer));
            frameCount = 0;
            fpsTimer = now;

            std::ostringstream title;
            title << std::fixed << std::setprecision(1)
                  << "Backrooms Level 0 | FPS: " << currentFPS
                  << std::setprecision(2)
                  << " | Pos: (" << gCamera.Position.x << ", "
                  << gCamera.Position.y << ", "
                  << gCamera.Position.z << ")"
                  << " | " << map.getZoneName(gCamera.Position.x, gCamera.Position.z)
                  << " | [F] Light: " << (gFlashlightOn ? "ON" : "OFF")
                  << " | [V] VHS: " << (gVHSMode ? "ON" : "OFF")
                  << " | [R] New Map | [F2] Shot | [ESC] Exit";
            glfwSetWindowTitle(window, title.str().c_str());
        }
    }

    glDeleteVertexArrays(1, &screenVAO);
    if (gFBO) {
        glDeleteFramebuffers(1, &gFBO);
        glDeleteTextures(1, &gColorTex);
        glDeleteRenderbuffers(1, &gRBO);
    }
    glfwTerminate();
    return 0;
}
