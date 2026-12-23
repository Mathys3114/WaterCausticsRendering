#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "water_caustics/camera.hpp"
#include "water_caustics/debug_ui.hpp"
#include "water_caustics/photon_tracer.hpp"
#include "water_caustics/scene.hpp"

#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

using water_caustics::render::CameraSettings;
using water_caustics::render::CameraState;
using water_caustics::render::cameraKeyCallback;
using water_caustics::render::getCameraSettings;

constexpr GLuint waterGridSubdivisions = 200;
constexpr float waterGridHalfExtent = 8.0F;
constexpr GLsizei causticMapResolution = 256;
constexpr float floorHeight = -2.5F;
constexpr float testCubeHalfExtent = 0.75F;

bool loadShaderSource(const std::string& path, std::string& source)
{
    std::ifstream file(path);
    if (!file) {
        std::cerr << "Failed to open shader file: " << path << '\n';
        return false;
    }

    source.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if (file.bad()) {
        std::cerr << "Failed to read shader file: " << path << '\n';
        return false;
    }
    return true;
}

bool expandWaveInclude(std::string& shaderSource, const std::string& waveSource)
{
    const std::string includeDirective = "#include \"wave.glsl\"";
    const std::size_t includePosition = shaderSource.find(includeDirective);
    if (includePosition == std::string::npos) {
        std::cerr << "Failed to find the wave shader include directive.\n";
        return false;
    }

    shaderSource.replace(includePosition, includeDirective.size(), waveSource);
    return true;
}

bool expandWaveParameters(std::string& waveSource, const std::string& parametersSource)
{
    const std::string includeDirective = "#include \"wave_parameters.inc\"";
    const std::size_t includePosition = waveSource.find(includeDirective);
    if (includePosition == std::string::npos) {
        std::cerr << "Failed to find the shared Gerstner wave parameters include.\n";
        return false;
    }

    waveSource.replace(includePosition, includeDirective.size(), parametersSource);
    return true;
}

bool createCausticsArrayTarget(GLuint& framebuffer, GLuint& texture, GLsizei layerCount)
{
    glGenFramebuffers(1, &framebuffer);
    glGenTextures(1, &texture);

    glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
    glTexImage3D(
        GL_TEXTURE_2D_ARRAY,
        0,
        GL_R16F,
        causticMapResolution,
        causticMapResolution,
        layerCount,
        0,
        GL_RED,
        GL_FLOAT,
        nullptr
    );
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture, 0, 0);

    const bool isComplete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    if (!isComplete) {
        std::cerr << "Failed to create a complete caustics texture array framebuffer.\n";
        glDeleteFramebuffers(1, &framebuffer);
        glDeleteTextures(1, &texture);
        framebuffer = 0;
        texture = 0;
        return false;
    }

    return true;
}

glm::mat4 createObjectModel(const water_caustics::render::SceneObject& object)
{
    glm::mat4 model = glm::translate(glm::mat4(1.0F), object.position);
    model = glm::rotate(model, glm::radians(object.rotationDegrees.y), {0.0F, 1.0F, 0.0F});
    model = glm::rotate(model, glm::radians(object.rotationDegrees.x), {1.0F, 0.0F, 0.0F});
    model = glm::rotate(model, glm::radians(object.rotationDegrees.z), {0.0F, 0.0F, 1.0F});
    return glm::scale(model, object.scale / (2.0F * testCubeHalfExtent));
}

GLuint compileShader(GLenum type, const std::string& source)
{
    const GLuint shader = glCreateShader(type);
    const char* sourceText = source.c_str();
    glShaderSource(shader, 1, &sourceText, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == GL_FALSE) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(static_cast<std::size_t>(logLength), '\0');
        glGetShaderInfoLog(shader, logLength, nullptr, log.data());
        std::cerr << "Failed to compile shader:\n" << log << '\n';
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

GLuint createShaderProgram(const std::string& vertexSource, const std::string& fragmentSource)
{
    const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
    if (vertexShader == 0) {
        return 0;
    }

    const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (fragmentShader == 0) {
        glDeleteShader(vertexShader);
        return 0;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success == GL_FALSE) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(static_cast<std::size_t>(logLength), '\0');
        glGetProgramInfoLog(program, logLength, nullptr, log.data());
        std::cerr << "Failed to link shader program:\n" << log << '\n';
        glDeleteProgram(program);
        return 0;
    }

    return program;
}

struct GridMesh {
    std::vector<GLfloat> vertices;
    std::vector<GLuint> indices;
};

GridMesh createFlatGrid()
{
    constexpr GLuint verticesPerSide = waterGridSubdivisions + 1;
    constexpr float spacing = (2.0F * waterGridHalfExtent) / waterGridSubdivisions;

    GridMesh mesh;
    mesh.vertices.reserve(static_cast<std::size_t>(verticesPerSide) * verticesPerSide * 3);
    mesh.indices.reserve(
        static_cast<std::size_t>(waterGridSubdivisions) * waterGridSubdivisions * 6
    );

    for (GLuint row = 0; row < verticesPerSide; ++row) {
        for (GLuint column = 0; column < verticesPerSide; ++column) {
            mesh.vertices.push_back(-waterGridHalfExtent + spacing * column);
            mesh.vertices.push_back(0.0F);
            mesh.vertices.push_back(-waterGridHalfExtent + spacing * row);
        }
    }

    for (GLuint row = 0; row < waterGridSubdivisions; ++row) {
        for (GLuint column = 0; column < waterGridSubdivisions; ++column) {
            const GLuint topLeft = row * verticesPerSide + column;
            const GLuint bottomLeft = topLeft + verticesPerSide;
            const GLuint topRight = topLeft + 1;
            const GLuint bottomRight = bottomLeft + 1;

            mesh.indices.insert(mesh.indices.end(), {
                topLeft, bottomLeft, bottomRight,
                topLeft, bottomRight, topRight
            });
        }
    }

    return mesh;
}

std::vector<GLfloat> createCubeVertices(float halfExtent)
{
    const glm::vec3 faces[6][4] = {
        {
            {-halfExtent, halfExtent, -halfExtent},
            {-halfExtent, halfExtent, halfExtent},
            {halfExtent, halfExtent, halfExtent},
            {halfExtent, halfExtent, -halfExtent}
        },
        {
            {-halfExtent, -halfExtent, halfExtent},
            {-halfExtent, -halfExtent, -halfExtent},
            {halfExtent, -halfExtent, -halfExtent},
            {halfExtent, -halfExtent, halfExtent}
        },
        {
            {halfExtent, -halfExtent, -halfExtent},
            {halfExtent, halfExtent, -halfExtent},
            {halfExtent, halfExtent, halfExtent},
            {halfExtent, -halfExtent, halfExtent}
        },
        {
            {-halfExtent, -halfExtent, halfExtent},
            {-halfExtent, halfExtent, halfExtent},
            {-halfExtent, halfExtent, -halfExtent},
            {-halfExtent, -halfExtent, -halfExtent}
        },
        {
            {halfExtent, -halfExtent, halfExtent},
            {halfExtent, halfExtent, halfExtent},
            {-halfExtent, halfExtent, halfExtent},
            {-halfExtent, -halfExtent, halfExtent}
        },
        {
            {-halfExtent, -halfExtent, -halfExtent},
            {-halfExtent, halfExtent, -halfExtent},
            {halfExtent, halfExtent, -halfExtent},
            {halfExtent, -halfExtent, -halfExtent}
        }
    };
    const glm::vec3 normals[] = {
        {0.0F, 1.0F, 0.0F},
        {0.0F, -1.0F, 0.0F},
        {1.0F, 0.0F, 0.0F},
        {-1.0F, 0.0F, 0.0F},
        {0.0F, 0.0F, 1.0F},
        {0.0F, 0.0F, -1.0F}
    };
    constexpr GLuint triangleIndices[] = {0, 1, 2, 0, 2, 3};

    std::vector<GLfloat> vertices;
    vertices.reserve(6 * 6 * 6);
    for (GLuint face = 0; face < 6; ++face) {
        for (const GLuint index : triangleIndices) {
            const glm::vec3& position = faces[face][index];
            const glm::vec3& normal = normals[face];
            vertices.insert(vertices.end(), {
                position.x, position.y, position.z,
                normal.x, normal.y, normal.z
            });
        }
    }

    return vertices;
}

void framebufferSizeCallback(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

}

int main()
{
    std::string vertexSource;
    std::string fragmentSource;
    std::string photonVertexSource;
    std::string photonFragmentSource;
    std::string waveSource;
    std::string waveParametersSource;
    const std::string shaderDirectory = WATER_CAUSTICS_SHADER_DIR;
    if (!loadShaderSource(shaderDirectory + "/quad.vert", vertexSource)
        || !loadShaderSource(shaderDirectory + "/quad.frag", fragmentSource)
        || !loadShaderSource(shaderDirectory + "/caustics.vert", photonVertexSource)
        || !loadShaderSource(shaderDirectory + "/caustics.frag", photonFragmentSource)
        || !loadShaderSource(shaderDirectory + "/wave.glsl", waveSource)
        || !loadShaderSource(WATER_CAUSTICS_WAVE_PARAMETERS_FILE, waveParametersSource)
        || !expandWaveParameters(waveSource, waveParametersSource)
        || !expandWaveInclude(vertexSource, waveSource)) {
        return EXIT_FAILURE;
    }

    if (glfwInit() != GLFW_TRUE) {
        std::cerr << "Failed to initialize GLFW.\n";
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "WaterCausticsRendering", nullptr, nullptr);
    if (window == nullptr) {
        std::cerr << "Failed to create an OpenGL window.\n";
        glfwTerminate();
        return EXIT_FAILURE;
    }

    CameraState cameraState;
    water_caustics::render::DebugUiSettings uiSettings;
    glfwSetWindowUserPointer(window, &cameraState);
    glfwSetKeyCallback(window, cameraKeyCallback);
    glfwSetWindowTitle(
        window,
        "WaterCausticsRendering - Caustics test scene (1-4: camera, 5: scene, Space: water)"
    );

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    if (gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)) == 0) {
        std::cerr << "Failed to load OpenGL functions with GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    framebufferSizeCallback(window, framebufferWidth, framebufferHeight);

    const GLuint shaderProgram = createShaderProgram(vertexSource, fragmentSource);
    const GLuint photonProgram = createShaderProgram(photonVertexSource, photonFragmentSource);
    if (shaderProgram == 0 || photonProgram == 0) {
        glDeleteProgram(shaderProgram);
        glDeleteProgram(photonProgram);
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    const GLint modelLocation = glGetUniformLocation(shaderProgram, "model");
    const GLint viewLocation = glGetUniformLocation(shaderProgram, "view");
    const GLint projectionLocation = glGetUniformLocation(shaderProgram, "projection");
    const GLint timeLocation = glGetUniformLocation(shaderProgram, "time");
    const GLint normalMatrixLocation = glGetUniformLocation(shaderProgram, "normalMatrix");
    const GLint useVertexNormalsLocation = glGetUniformLocation(shaderProgram, "useVertexNormals");
    const GLint lightDirectionLocation = glGetUniformLocation(shaderProgram, "lightDirection");
    const GLint cameraPositionLocation = glGetUniformLocation(shaderProgram, "cameraPosition");
    const GLint waveAmplitudeLocation = glGetUniformLocation(shaderProgram, "waveAmplitude");
    const GLint surfaceColorLocation = glGetUniformLocation(shaderProgram, "surfaceColor");
    const GLint surfaceOpacityLocation = glGetUniformLocation(shaderProgram, "surfaceOpacity");
    const GLint specularStrengthLocation = glGetUniformLocation(shaderProgram, "specularStrength");
    const GLint causticStrengthLocation = glGetUniformLocation(shaderProgram, "causticStrength");
    const GLint causticsMapLocation = glGetUniformLocation(shaderProgram, "causticsMap");
    const GLint causticObjectLayerLocation = glGetUniformLocation(shaderProgram, "causticObjectLayer");
    const GLint causticFloorOriginLocation = glGetUniformLocation(shaderProgram, "causticFloorOrigin");
    const GLint causticFloorExtentLocation = glGetUniformLocation(shaderProgram, "causticFloorExtent");
    if (modelLocation < 0 || viewLocation < 0 || projectionLocation < 0 || timeLocation < 0
        || normalMatrixLocation < 0 || useVertexNormalsLocation < 0
        || lightDirectionLocation < 0 || cameraPositionLocation < 0
        || waveAmplitudeLocation < 0 || surfaceColorLocation < 0 || surfaceOpacityLocation < 0
        || specularStrengthLocation < 0 || causticStrengthLocation < 0
        || causticsMapLocation < 0 || causticObjectLayerLocation < 0
        || causticFloorOriginLocation < 0 || causticFloorExtentLocation < 0) {
        std::cerr << "Failed to find a required uniform in the shader program.\n";
        glDeleteProgram(shaderProgram);
        glDeleteProgram(photonProgram);
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    GLuint causticsFramebuffer = 0;
    GLuint causticsTexture = 0;
    const GLsizei causticLayerCount = static_cast<GLsizei>(
        1 + 6 * (1 + water_caustics::render::getSeabedObjects().size())
    );
    GLint maximumArrayLayers = 0;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maximumArrayLayers);
    if (causticLayerCount > maximumArrayLayers) {
        std::cerr << "The caustics texture array exceeds the supported layer count.\n";
        glDeleteProgram(shaderProgram);
        glDeleteProgram(photonProgram);
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }
    if (!createCausticsArrayTarget(causticsFramebuffer, causticsTexture, causticLayerCount)) {
        glDeleteFramebuffers(1, &causticsFramebuffer);
        glDeleteTextures(1, &causticsTexture);
        glDeleteProgram(shaderProgram);
        glDeleteProgram(photonProgram);
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    const GridMesh mesh = createFlatGrid();
    constexpr GLfloat floorVertices[] = {
        -waterGridHalfExtent, 0.0F, -waterGridHalfExtent,
        -waterGridHalfExtent, 0.0F,  waterGridHalfExtent,
         waterGridHalfExtent, 0.0F,  waterGridHalfExtent,
        -waterGridHalfExtent, 0.0F, -waterGridHalfExtent,
         waterGridHalfExtent, 0.0F,  waterGridHalfExtent,
         waterGridHalfExtent, 0.0F, -waterGridHalfExtent
    };
    const std::vector<GLfloat> cubeVertices = createCubeVertices(testCubeHalfExtent);

    const glm::mat4 waterModel(1.0F);
    const glm::mat3 waterNormalMatrix = glm::inverseTranspose(glm::mat3(waterModel));
    const glm::mat4 floorModel = glm::translate(
        glm::mat4(1.0F),
        glm::vec3(0.0F, floorHeight, 0.0F)
    );
    const glm::mat3 floorNormalMatrix = glm::inverseTranspose(glm::mat3(floorModel));
    const glm::mat4 cubeModel = glm::translate(
        glm::mat4(1.0F),
        glm::vec3(0.0F, floorHeight + testCubeHalfExtent, 0.0F)
    );
    const glm::mat3 cubeNormalMatrix = glm::inverseTranspose(glm::mat3(cubeModel));
    const glm::vec3 lightDirection = glm::normalize(glm::vec3(-0.8F, 0.5F, 0.1F));
    const glm::vec2 causticFloorOrigin(-waterGridHalfExtent);
    const glm::vec2 causticFloorExtent(2.0F * waterGridHalfExtent);
    const auto& seabedObjects = water_caustics::render::getSeabedObjects();
    std::vector<glm::mat4> seabedModels;
    std::vector<water_caustics::render::PhotonBox> seabedPhotonBoxes;
    seabedModels.reserve(seabedObjects.size());
    seabedPhotonBoxes.reserve(seabedObjects.size());
    for (std::size_t index = 0; index < seabedObjects.size(); ++index) {
        const glm::mat4 model = createObjectModel(seabedObjects[index]);
        seabedModels.push_back(model);
        seabedPhotonBoxes.push_back(water_caustics::render::createPhotonBox(
            model,
            1 + static_cast<int>((index + 1) * 6),
            testCubeHalfExtent
        ));
    }
    const std::vector<water_caustics::render::PhotonBox> testPhotonBoxes = {
        water_caustics::render::createPhotonBox(
            cubeModel,
            1,
            testCubeHalfExtent
        )
    };
    GLuint vertexArray = 0;
    GLuint vertexBuffer = 0;
    GLuint indexBuffer = 0;
    GLuint floorVertexArray = 0;
    GLuint floorVertexBuffer = 0;
    GLuint cubeVertexArray = 0;
    GLuint cubeVertexBuffer = 0;
    GLuint photonVertexArray = 0;
    GLuint photonVertexBuffer = 0;
    glGenVertexArrays(1, &vertexArray);
    glGenBuffers(1, &vertexBuffer);
    glGenBuffers(1, &indexBuffer);
    glGenVertexArrays(1, &floorVertexArray);
    glGenBuffers(1, &floorVertexBuffer);
    glGenVertexArrays(1, &cubeVertexArray);
    glGenBuffers(1, &cubeVertexBuffer);
    glGenVertexArrays(1, &photonVertexArray);
    glGenBuffers(1, &photonVertexBuffer);

    glBindVertexArray(vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(GLfloat)),
        mesh.vertices.data(),
        GL_STATIC_DRAW
    );
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(GLuint)),
        mesh.indices.data(),
        GL_STATIC_DRAW
    );
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    glBindVertexArray(floorVertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, floorVertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(floorVertices), floorVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    glBindVertexArray(cubeVertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVertexBuffer);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(cubeVertices.size() * sizeof(GLfloat)),
        cubeVertices.data(),
        GL_STATIC_DRAW
    );
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(GLfloat), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        1,
        3,
        GL_FLOAT,
        GL_FALSE,
        6 * sizeof(GLfloat),
        reinterpret_cast<void*>(3 * sizeof(GLfloat))
    );
    glEnableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    glBindVertexArray(photonVertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, photonVertexBuffer);
    glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        sizeof(water_caustics::render::PhotonHit),
        reinterpret_cast<void*>(offsetof(water_caustics::render::PhotonHit, uv))
    );
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        1,
        1,
        GL_FLOAT,
        GL_FALSE,
        sizeof(water_caustics::render::PhotonHit),
        reinterpret_cast<void*>(offsetof(water_caustics::render::PhotonHit, energy))
    );
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        2,
        1,
        GL_FLOAT,
        GL_FALSE,
        sizeof(water_caustics::render::PhotonHit),
        reinterpret_cast<void*>(offsetof(water_caustics::render::PhotonHit, pointSize))
    );
    glEnableVertexAttribArray(2);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    glUseProgram(shaderProgram);
    glUniform1i(causticsMapLocation, 0);
    glUniform2fv(causticFloorOriginLocation, 1, glm::value_ptr(causticFloorOrigin));
    glUniform2fv(causticFloorExtentLocation, 1, glm::value_ptr(causticFloorExtent));
    glUniform1i(causticObjectLayerLocation, 1);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_PROGRAM_POINT_SIZE);

    glBindFramebuffer(GL_FRAMEBUFFER, causticsFramebuffer);
    glViewport(0, 0, causticMapResolution, causticMapResolution);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    const GLfloat clearCaustics[] = {0.0F};
    for (GLint layer = 0; layer < causticLayerCount; ++layer) {
        glFramebufferTextureLayer(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            causticsTexture,
            0,
            layer
        );
        glClearBufferfv(GL_COLOR, 0, clearCaustics);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    std::vector<bool> previousActiveLayers(static_cast<std::size_t>(causticLayerCount), false);

    glUseProgram(shaderProgram);
    glUniform3fv(lightDirectionLocation, 1, glm::value_ptr(lightDirection));

    water_caustics::render::DebugUi debugUi;
    if (!debugUi.initialize(window)) {
        const GLuint buffers[] = {vertexBuffer, indexBuffer, floorVertexBuffer, cubeVertexBuffer,
                                  photonVertexBuffer};
        glDeleteBuffers(5, buffers);
        const GLuint vertexArrays[] = {
            vertexArray, floorVertexArray, cubeVertexArray, photonVertexArray
        };
        glDeleteVertexArrays(4, vertexArrays);
        glDeleteFramebuffers(1, &causticsFramebuffer);
        glDeleteTextures(1, &causticsTexture);
        glDeleteProgram(shaderProgram);
        glDeleteProgram(photonProgram);
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
        debugUi.beginFrame();
        debugUi.draw(cameraState, uiSettings);
        const float currentTime = static_cast<float>(glfwGetTime());
        const auto& photonBoxes = cameraState.scene
                == water_caustics::render::ScenePreset::Seabed
            ? seabedPhotonBoxes
            : testPhotonBoxes;
        const auto layerHits = water_caustics::render::tracePhotons(
            currentTime,
            photonBoxes,
            causticLayerCount,
            waterGridHalfExtent,
            floorHeight,
            uiSettings.photonGridSubdivisions,
            causticMapResolution,
            uiSettings.waveAmplitude,
            lightDirection
        );

        std::vector<GLint> layerFirstHit(static_cast<std::size_t>(causticLayerCount), 0);
        std::vector<GLsizei> layerHitCount(static_cast<std::size_t>(causticLayerCount), 0);
        std::vector<water_caustics::render::PhotonHit> photonHits;
        for (std::size_t layer = 0; layer < layerHits.size(); ++layer) {
            layerFirstHit[layer] = static_cast<GLint>(photonHits.size());
            layerHitCount[layer] = static_cast<GLsizei>(layerHits[layer].size());
            photonHits.insert(photonHits.end(), layerHits[layer].begin(), layerHits[layer].end());
        }

        glBindBuffer(GL_ARRAY_BUFFER, photonVertexBuffer);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(photonHits.size() * sizeof(water_caustics::render::PhotonHit)),
            photonHits.data(),
            GL_DYNAMIC_DRAW
        );
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glBindFramebuffer(GL_FRAMEBUFFER, causticsFramebuffer);
        glViewport(0, 0, causticMapResolution, causticMapResolution);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glUseProgram(photonProgram);
        glBindVertexArray(photonVertexArray);
        for (GLint layer = 0; layer < causticLayerCount; ++layer) {
            const std::size_t layerIndex = static_cast<std::size_t>(layer);
            const bool hasPhotons = layerHitCount[layerIndex] > 0;
            if (!hasPhotons && !previousActiveLayers[layerIndex]) {
                continue;
            }

            glFramebufferTextureLayer(
                GL_FRAMEBUFFER,
                GL_COLOR_ATTACHMENT0,
                causticsTexture,
                0,
                layer
            );
            glClearBufferfv(GL_COLOR, 0, clearCaustics);
            if (hasPhotons) {
                glDrawArrays(GL_POINTS, layerFirstHit[layerIndex], layerHitCount[layerIndex]);
            }
            previousActiveLayers[layerIndex] = hasPhotons;
        }
        glBindVertexArray(0);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, framebufferWidth, framebufferHeight);
        glEnable(GL_DEPTH_TEST);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(shaderProgram);

        if (framebufferWidth > 0 && framebufferHeight > 0) {
            const float aspectRatio = static_cast<float>(framebufferWidth)
                / static_cast<float>(framebufferHeight);
            const glm::mat4 projection = glm::perspective(
                glm::radians(45.0F),
                aspectRatio,
                0.1F,
                100.0F
            );
            const CameraSettings camera = getCameraSettings(cameraState.preset);
            const glm::mat4 view = glm::lookAt(camera.position, camera.target, camera.up);
            glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, glm::value_ptr(projection));
            glUniformMatrix4fv(viewLocation, 1, GL_FALSE, glm::value_ptr(view));
            glUniform3fv(cameraPositionLocation, 1, glm::value_ptr(camera.position));
        }

        glClearColor(0.02F, 0.04F, 0.08F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUniform1f(timeLocation, currentTime);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, causticsTexture);

        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(floorModel));
        glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(floorNormalMatrix));
        glUniform1f(waveAmplitudeLocation, 0.0F);
        glUniform3f(surfaceColorLocation, 0.29F, 0.24F, 0.17F);
        glUniform1f(surfaceOpacityLocation, 1.0F);
        glUniform1f(specularStrengthLocation, 0.05F);
        glUniform1f(causticStrengthLocation, uiSettings.causticStrength);
        glUniform1i(useVertexNormalsLocation, GL_FALSE);
        glBindVertexArray(floorVertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        if (cameraState.scene == water_caustics::render::ScenePreset::CausticsTest) {
            glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(cubeModel));
            glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(cubeNormalMatrix));
            glUniform1f(waveAmplitudeLocation, 0.0F);
            glUniform3f(surfaceColorLocation, 0.72F, 0.32F, 0.12F);
            glUniform1f(surfaceOpacityLocation, 1.0F);
            glUniform1f(specularStrengthLocation, 0.12F);
            glUniform1f(causticStrengthLocation, uiSettings.causticStrength);
            glUniform1i(causticObjectLayerLocation, 1);
            glUniform1i(useVertexNormalsLocation, GL_TRUE);
            glBindVertexArray(cubeVertexArray);
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(cubeVertices.size() / 6));
        } else {
            glUniform1f(waveAmplitudeLocation, 0.0F);
            glUniform1f(surfaceOpacityLocation, 1.0F);
            glUniform1f(specularStrengthLocation, 0.08F);
            glUniform1f(causticStrengthLocation, uiSettings.causticStrength);
            glUniform1i(useVertexNormalsLocation, GL_TRUE);
            glBindVertexArray(cubeVertexArray);

            for (std::size_t index = 0; index < seabedObjects.size(); ++index) {
                const auto& object = seabedObjects[index];
                const glm::mat4& model = seabedModels[index];
                const glm::mat3 normalMatrix = glm::inverseTranspose(glm::mat3(model));
                glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
                glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(normalMatrix));
                glUniform3fv(surfaceColorLocation, 1, glm::value_ptr(object.color));
                glUniform1i(
                    causticObjectLayerLocation,
                    1 + static_cast<GLint>((index + 1) * 6)
                );
                glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(cubeVertices.size() / 6));
            }
        }

        if (cameraState.showWaterSurface) {
            glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(waterModel));
            glUniformMatrix3fv(normalMatrixLocation, 1, GL_FALSE, glm::value_ptr(waterNormalMatrix));
            glUniform1f(waveAmplitudeLocation, uiSettings.waveAmplitude);
            glUniform3f(surfaceColorLocation, 0.08F, 0.52F, 0.68F);
            glUniform1f(surfaceOpacityLocation, 0.52F);
            glUniform1f(specularStrengthLocation, 0.45F);
            glUniform1f(causticStrengthLocation, 0.0F);
            glUniform1i(useVertexNormalsLocation, GL_FALSE);
            glBindVertexArray(vertexArray);
            glDrawElements(
                GL_TRIANGLES,
                static_cast<GLsizei>(mesh.indices.size()),
                GL_UNSIGNED_INT,
                nullptr
            );
        }

        debugUi.render();
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    const GLuint buffers[] = {vertexBuffer, indexBuffer};
    glDeleteBuffers(2, buffers);
    glDeleteBuffers(1, &floorVertexBuffer);
    glDeleteBuffers(1, &cubeVertexBuffer);
    glDeleteBuffers(1, &photonVertexBuffer);
    const GLuint vertexArrays[] = {vertexArray, floorVertexArray, cubeVertexArray, photonVertexArray};
    glDeleteVertexArrays(4, vertexArrays);
    glDeleteFramebuffers(1, &causticsFramebuffer);
    glDeleteTextures(1, &causticsTexture);
    glDeleteProgram(shaderProgram);
    glDeleteProgram(photonProgram);
    debugUi.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}
