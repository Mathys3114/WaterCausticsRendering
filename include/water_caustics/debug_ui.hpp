#pragma once

#include "water_caustics/camera.hpp"

struct GLFWwindow;

namespace water_caustics::render {

struct DebugUiSettings {
    float waveAmplitude = 0.2F;
    float causticStrength = 1.0F;
    int photonGridSubdivisions = 300;
};

class DebugUi {
public:
    bool initialize(GLFWwindow* window);
    void beginFrame();
    void draw(CameraState& camera, DebugUiSettings& settings);
    void render();
    void shutdown();

private:
    bool glfwBackendInitialized_ = false;
    bool openglBackendInitialized_ = false;
};

} // namespace water_caustics::render
