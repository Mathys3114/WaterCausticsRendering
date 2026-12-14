#pragma once

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

namespace water_caustics::render {

enum class CameraPreset {
    ThreeQuarter,
    Top,
    Front,
    Side
};

struct CameraState {
    CameraPreset preset = CameraPreset::ThreeQuarter;
    bool showWaterSurface = false;
};

struct CameraSettings {
    glm::vec3 position;
    glm::vec3 target;
    glm::vec3 up;
};

inline CameraSettings getCameraSettings(CameraPreset preset)
{
    switch (preset) {
    case CameraPreset::Top:
        return {
            glm::vec3(0.0F, 20.0F, 0.0F),
            glm::vec3(0.0F, 0.0F, 0.0F),
            glm::vec3(0.0F, 0.0F, -1.0F)
        };
    case CameraPreset::Front:
        return {
            glm::vec3(0.0F, 1.0F, 16.0F),
            glm::vec3(0.0F, 0.0F, 0.0F),
            glm::vec3(0.0F, 1.0F, 0.0F)
        };
    case CameraPreset::Side:
        return {
            glm::vec3(16.0F, 4.0F, 0.0F),
            glm::vec3(0.0F, -0.8F, 0.0F),
            glm::vec3(0.0F, 1.0F, 0.0F)
        };
    case CameraPreset::ThreeQuarter:
    default:
        return {
            glm::vec3(5.0F, 5.0F, 8.0F),
            glm::vec3(1.0F, -1.0F, 0.0F),
            glm::vec3(0.0F, 1.0F, 0.0F)
        };
    }
}

inline void cameraKeyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) {
        return;
    }

    auto* cameraState = static_cast<CameraState*>(glfwGetWindowUserPointer(window));
    if (cameraState == nullptr) {
        return;
    }

    if (key == GLFW_KEY_SPACE) {
        cameraState->showWaterSurface = !cameraState->showWaterSurface;
        glfwSetWindowTitle(
            window,
            cameraState->showWaterSurface
                ? "WaterCausticsRendering - Water visible"
                : "WaterCausticsRendering - Water hidden"
        );
        return;
    }

    const char* presetTitle = nullptr;
    switch (key) {
    case GLFW_KEY_1:
        cameraState->preset = CameraPreset::ThreeQuarter;
        presetTitle = "WaterCausticsRendering - Three-quarter view";
        break;
    case GLFW_KEY_2:
        cameraState->preset = CameraPreset::Top;
        presetTitle = "WaterCausticsRendering - Top view";
        break;
    case GLFW_KEY_3:
        cameraState->preset = CameraPreset::Front;
        presetTitle = "WaterCausticsRendering - Front view";
        break;
    case GLFW_KEY_4:
        cameraState->preset = CameraPreset::Side;
        presetTitle = "WaterCausticsRendering - Side view";
        break;
    default:
        return;
    }

    glfwSetWindowTitle(window, presetTitle);
}

}