#pragma once

#include <glm/glm.hpp>

#include <vector>

namespace water_caustics::render {

struct SceneObject {
    glm::vec3 position;
    glm::vec3 scale;
    glm::vec3 rotationDegrees;
    glm::vec3 color;
};

inline const std::vector<SceneObject>& getSeabedObjects()
{
    static const std::vector<SceneObject> objects = {
        {{-2.4F, -2.22F, -1.6F}, {5.2F, 0.36F, 3.2F}, {0.0F, 0.0F, -12.0F}, {0.32F, 0.30F, 0.25F}},
        {{2.5F, -2.28F, 1.5F}, {4.5F, 0.42F, 3.0F}, {0.0F, 0.0F, 9.0F}, {0.38F, 0.34F, 0.27F}},
        {{-4.3F, -1.68F, -3.4F}, {1.6F, 1.15F, 1.4F}, {8.0F, -18.0F, 12.0F}, {0.42F, 0.36F, 0.28F}},
        {{-1.6F, -1.72F, 2.8F}, {1.35F, 1.25F, 1.55F}, {-11.0F, 14.0F, -8.0F}, {0.36F, 0.33F, 0.27F}},
        {{4.0F, -1.72F, -2.5F}, {1.45F, 1.3F, 1.35F}, {12.0F, 21.0F, 6.0F}, {0.45F, 0.37F, 0.27F}},
        {{0.5F, -1.55F, 4.0F}, {0.65F, 1.9F, 0.7F}, {0.0F, 0.0F, -5.0F}, {0.34F, 0.39F, 0.31F}},
        {{2.8F, -2.03F, -3.0F}, {0.8F, 0.7F, 0.8F}, {0.0F, 17.0F, 0.0F}, {0.65F, 0.28F, 0.19F}},
        {{2.8F, -1.54F, -3.0F}, {0.22F, 1.0F, 0.24F}, {0.0F, 0.0F, -18.0F}, {0.78F, 0.34F, 0.22F}},
        {{2.45F, -1.42F, -3.0F}, {0.2F, 0.76F, 0.22F}, {0.0F, 0.0F, 24.0F}, {0.82F, 0.39F, 0.25F}},
        {{3.12F, -1.34F, -3.0F}, {0.2F, 0.9F, 0.22F}, {0.0F, 0.0F, -29.0F}, {0.76F, 0.31F, 0.2F}}
    };
    return objects;
}

} // namespace water_caustics::render
