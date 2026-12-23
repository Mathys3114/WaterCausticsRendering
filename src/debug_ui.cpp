#include "water_caustics/debug_ui.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <iostream>

namespace water_caustics::render {

namespace {

void cameraKeyCallbackWhenUiIsNotCapturing(GLFWwindow* window,
                                           int key,
                                           int scanCode,
                                           int action,
                                           int modifiers)
{
    if (ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureKeyboard) {
        return;
    }
    cameraKeyCallback(window, key, scanCode, action, modifiers);
}

}

bool DebugUi::initialize(GLFWwindow* window)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    glfwSetKeyCallback(window, cameraKeyCallbackWhenUiIsNotCapturing);
    glfwBackendInitialized_ = ImGui_ImplGlfw_InitForOpenGL(window, true);
    if (!glfwBackendInitialized_) {
        std::cerr << "Failed to initialize the Dear ImGui GLFW backend.\n";
        shutdown();
        return false;
    }

    openglBackendInitialized_ = ImGui_ImplOpenGL3_Init("#version 330 core");
    if (!openglBackendInitialized_) {
        std::cerr << "Failed to initialize the Dear ImGui OpenGL backend.\n";
        shutdown();
        return false;
    }

    return true;
}

void DebugUi::beginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void DebugUi::draw(CameraState& camera, DebugUiSettings& settings)
{
    ImGui::SetNextWindowSize(ImVec2(330.0F, 0.0F), ImGuiCond_FirstUseEver);
    ImGui::Begin("Water Caustics - controles");

    const ImGuiIO& io = ImGui::GetIO();
    const float frameTimeMilliseconds = io.Framerate > 0.0F
        ? 1000.0F / io.Framerate
        : 0.0F;
    ImGui::Text("FPS : %.1f  |  %.2f ms", io.Framerate, frameTimeMilliseconds);
    ImGui::Separator();

    int selectedScene = camera.scene == ScenePreset::Seabed ? 1 : 0;
    const char* scenes[] = {"Test caustiques", "Fond marin"};
    if (ImGui::Combo("Scene", &selectedScene, scenes, 2)) {
        camera.scene = selectedScene == 1 ? ScenePreset::Seabed : ScenePreset::CausticsTest;
    }
    ImGui::Checkbox("Afficher la surface de l'eau", &camera.showWaterSurface);

    const char* cameras[] = {"Trois-quarts", "Dessus", "Face", "Cote"};
    int selectedCamera = static_cast<int>(camera.preset);
    if (ImGui::Combo("Camera", &selectedCamera, cameras, 4)) {
        camera.preset = static_cast<CameraPreset>(selectedCamera);
    }

    ImGui::Separator();
    ImGui::SliderFloat("Amplitude des vagues", &settings.waveAmplitude, 0.0F, 0.5F, "%.3f");
    ImGui::SliderFloat("Intensite des caustiques", &settings.causticStrength, 0.0F, 4.0F, "%.2f");
    ImGui::SliderInt(
        "Echantillonnage photons",
        &settings.photonGridSubdivisions,
        64,
        450
    );
    ImGui::Text(
        "%d photons / image",
        settings.photonGridSubdivisions * settings.photonGridSubdivisions
    );

    ImGui::End();
}

void DebugUi::render()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void DebugUi::shutdown()
{
    if (openglBackendInitialized_) {
        ImGui_ImplOpenGL3_Shutdown();
        openglBackendInitialized_ = false;
    }
    if (glfwBackendInitialized_) {
        ImGui_ImplGlfw_Shutdown();
        glfwBackendInitialized_ = false;
    }
    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui::DestroyContext();
    }
}

} // namespace water_caustics::render
