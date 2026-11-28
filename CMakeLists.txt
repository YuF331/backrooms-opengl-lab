cmake_minimum_required(VERSION 3.16)
project(BackroomsOpenGL LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build GLFW from bundled course source
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw-3.4)

# GLAD static library
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

# Main executable
add_executable(BackroomsOpenGL
    src/main.cpp
    src/BackroomsMap.cpp
    src/MeshBuilder.cpp
    src/MinimapRenderer.cpp
)

target_include_directories(BackroomsOpenGL PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/glad/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/glm
)

find_package(OpenGL REQUIRED)

target_link_libraries(BackroomsOpenGL PRIVATE
    glad
    glfw
    OpenGL::GL
)

if (WIN32)
    target_link_libraries(BackroomsOpenGL PRIVATE imm32)
endif()

if (MSVC)
    target_compile_options(BackroomsOpenGL PRIVATE /W3 /utf-8)
    target_compile_definitions(BackroomsOpenGL PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(BackroomsOpenGL PRIVATE -Wall -Wextra)
endif()

# Copy external GLSL shaders next to the built executable so runtime disk loading always works
add_custom_command(TARGET BackroomsOpenGL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        $<TARGET_FILE_DIR:BackroomsOpenGL>/shaders
)
