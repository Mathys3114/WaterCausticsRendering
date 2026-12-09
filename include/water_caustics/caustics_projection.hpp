#pragma once

#include <glm/glm.hpp>

namespace water_caustics {

struct PlanarCausticsReceiver {
    glm::vec3 origin{0.0F};
    glm::vec3 axisU{1.0F, 0.0F, 0.0F};
    glm::vec3 axisV{0.0F, 0.0F, 1.0F};
    glm::vec2 extent{1.0F};

    glm::vec3 normal() const
    {
        return glm::normalize(glm::cross(axisV, axisU));
    }

    glm::vec2 project(const glm::vec3& position) const
    {
        const glm::vec3 relativePosition = position - origin;
        return {
            glm::dot(relativePosition, axisU) / extent.x,
            glm::dot(relativePosition, axisV) / extent.y
        };
    }
};

} // namespace water_caustics