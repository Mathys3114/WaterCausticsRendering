cmake_minimum_required(VERSION 3.21)

if(NOT CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
endif()

project(WaterCausticsRendering
    VERSION 0.1.0
    LANGUAGES CXX
)

find_package(OpenGL REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

add_executable(WaterCausticsRendering
    src/main.cpp
    src/debug_ui.cpp
)

target_compile_features(WaterCausticsRendering PRIVATE cxx_std_17)
target_include_directories(WaterCausticsRendering PRIVATE include)
set_target_properties(WaterCausticsRendering PROPERTIES
    CXX_EXTENSIONS OFF
)
target_compile_definitions(WaterCausticsRendering PRIVATE
    WATER_CAUSTICS_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    WATER_CAUSTICS_WAVE_PARAMETERS_FILE="${CMAKE_CURRENT_SOURCE_DIR}/include/water_caustics/wave_parameters.inc"
)

target_link_libraries(WaterCausticsRendering PRIVATE
    glad::glad
    glfw
    glm::glm
    imgui::imgui
    OpenGL::GL
)

include(CTest)
if(BUILD_TESTING)
    add_executable(caustics_projection_tests
        tests/caustics_projection_tests.cpp
    )
    target_compile_features(caustics_projection_tests PRIVATE cxx_std_17)
    target_include_directories(caustics_projection_tests PRIVATE include)
    target_link_libraries(caustics_projection_tests PRIVATE glm::glm)
    add_test(NAME caustics_projection_tests COMMAND caustics_projection_tests)

    add_executable(photon_tracer_tests
        tests/photon_tracer_tests.cpp
    )
    target_compile_features(photon_tracer_tests PRIVATE cxx_std_17)
    target_include_directories(photon_tracer_tests PRIVATE include)
    target_link_libraries(photon_tracer_tests PRIVATE glm::glm)
    add_test(NAME photon_tracer_tests COMMAND photon_tracer_tests)
endif()
