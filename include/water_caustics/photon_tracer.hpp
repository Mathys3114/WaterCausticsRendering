#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace water_caustics::render {

struct PhotonHit {
    glm::vec2 uv;
    float energy;
    float pointSize;
};

struct PhotonBox {
    glm::mat4 worldToLocal;
    float halfExtent;
    int firstCausticLayer;
    std::array<float, 6> faceAreas;
    std::array<float, 6> facePointSizes;
};

struct BoxIntersection {
    float distance;
    int face;
    glm::vec3 localPosition;
};

namespace detail {

struct WaveParameters {
    glm::vec2 direction;
    float wavelength;
    float phaseSpeed;
    float amplitudeWeight;
    float choppiness;
    float phaseOffset;
};

struct WaveSample {
    glm::vec3 displacement{0.0F};
    glm::vec3 tangentX{1.0F, 0.0F, 0.0F};
    glm::vec3 tangentZ{0.0F, 0.0F, 1.0F};
};

inline float random01(float seed)
{
    const float value = std::sin(seed * 127.1F + 311.7F) * 43758.5453F;
    return value - std::floor(value);
}

inline const std::array<WaveParameters, 6>& waveParameters()
{
    static const std::array<WaveParameters, 6> parameters = [] {
        struct BaseWave {
            glm::vec2 direction;
            float wavelength;
            float phaseSpeed;
            float amplitudeWeight;
            float choppiness;
            float seed;
        };
        constexpr BaseWave baseWaves[] = {
            {{0.8F, 0.6F}, 2.5F, 0.80F, 0.20F, 0.65F, 1.0F},
            {{-0.2F, 1.0F}, 3.4F, 0.66F, 0.27F, 0.70F, 2.0F},
            {{0.3F, 0.1F}, 2.5F, 0.80F, 0.10F, 0.65F, 3.0F},
            {{-0.2F, 1.0F}, 3.4F, 0.66F, 0.27F, 0.70F, 4.0F},
            {{-0.8F, 0.6F}, 3.5F, 0.80F, 0.10F, 0.65F, 5.0F},
            {{-0.2F, 0.0F}, 3.4F, 0.66F, 0.27F, 0.70F, 6.0F}
        };

        std::array<WaveParameters, 6> result{};
        for (std::size_t index = 0; index < result.size(); ++index) {
            const BaseWave& base = baseWaves[index];
            const float angle = (random01(base.seed) - 0.5F) * 0.18F;
            const float angleCosine = std::cos(angle);
            const float angleSine = std::sin(angle);
            result[index] = {
                glm::vec2(
                    angleCosine * base.direction.x - angleSine * base.direction.y,
                    angleSine * base.direction.x + angleCosine * base.direction.y
                ),
                base.wavelength * (0.95F + 0.1F * random01(base.seed + 1.0F)),
                base.phaseSpeed * (0.97F + 0.06F * random01(base.seed + 2.0F)),
                base.amplitudeWeight * (0.92F + 0.16F * random01(base.seed + 3.0F)),
                base.choppiness,
                6.2831853F * random01(base.seed + 4.0F)
            };
            result[index].direction = glm::normalize(result[index].direction);
        }
        return result;
    }();
    return parameters;
}

inline WaveSample evaluateWave(const glm::vec2& position, float time, float amplitude)
{
    WaveSample wave;
    for (const WaveParameters& parameters : waveParameters()) {
        const float waveNumber = 6.2831853F / parameters.wavelength;
        const float phase = waveNumber * glm::dot(parameters.direction, position)
            - waveNumber * parameters.phaseSpeed * time
            + parameters.phaseOffset;
        const float sinePhase = std::sin(phase);
        const float cosinePhase = std::cos(phase);
        const float componentAmplitude = amplitude * parameters.amplitudeWeight;
        const float horizontalAmplitude = componentAmplitude * parameters.choppiness;
        const float directionX = parameters.direction.x;
        const float directionZ = parameters.direction.y;

        wave.displacement += glm::vec3(
            directionX * horizontalAmplitude * cosinePhase,
            componentAmplitude * sinePhase,
            directionZ * horizontalAmplitude * cosinePhase
        );
        wave.tangentX += glm::vec3(
            -horizontalAmplitude * waveNumber * directionX * directionX * sinePhase,
            componentAmplitude * waveNumber * directionX * cosinePhase,
            -horizontalAmplitude * waveNumber * directionX * directionZ * sinePhase
        );
        wave.tangentZ += glm::vec3(
            -horizontalAmplitude * waveNumber * directionX * directionZ * sinePhase,
            componentAmplitude * waveNumber * directionZ * cosinePhase,
            -horizontalAmplitude * waveNumber * directionZ * directionZ * sinePhase
        );
    }
    return wave;
}

inline glm::vec2 projectToFace(const glm::vec3& position, float halfExtent, int face)
{
    const float inverseExtent = 1.0F / (2.0F * halfExtent);
    switch (face) {
    case 0:
        return {(position.z + halfExtent) * inverseExtent, (position.y + halfExtent) * inverseExtent};
    case 1:
        return {(halfExtent - position.z) * inverseExtent, (position.y + halfExtent) * inverseExtent};
    case 2:
        return {(position.x + halfExtent) * inverseExtent, (position.z + halfExtent) * inverseExtent};
    case 3:
        return {(position.x + halfExtent) * inverseExtent, (halfExtent - position.z) * inverseExtent};
    case 4:
        return {(halfExtent - position.x) * inverseExtent, (position.y + halfExtent) * inverseExtent};
    default:
        return {(position.x + halfExtent) * inverseExtent, (position.y + halfExtent) * inverseExtent};
    }
}

}

inline bool intersectBox(const glm::vec3& origin,
                         const glm::vec3& direction,
                         float halfExtent,
                         BoxIntersection& intersection)
{
    float nearDistance = -std::numeric_limits<float>::infinity();
    float farDistance = std::numeric_limits<float>::infinity();
    int nearFace = -1;
    int farFace = -1;

    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < 0.000001F) {
            if (origin[axis] < -halfExtent || origin[axis] > halfExtent) {
                return false;
            }
            continue;
        }

        const float firstDistance = (-halfExtent - origin[axis]) / direction[axis];
        const float secondDistance = (halfExtent - origin[axis]) / direction[axis];
        const float axisNear = std::min(firstDistance, secondDistance);
        const float axisFar = std::max(firstDistance, secondDistance);
        const int axisNearFace = axis * 2 + (direction[axis] > 0.0F ? 1 : 0);
        const int axisFarFace = axis * 2 + (direction[axis] > 0.0F ? 0 : 1);
        if (axisNear > nearDistance) {
            nearDistance = axisNear;
            nearFace = axisNearFace;
        }
        if (axisFar < farDistance) {
            farDistance = axisFar;
            farFace = axisFarFace;
        }
        if (nearDistance > farDistance) {
            return false;
        }
    }

    const bool startsInside = nearDistance < 0.0F;
    const float distance = startsInside ? farDistance : nearDistance;
    const int face = startsInside ? farFace : nearFace;
    if (distance <= 0.0F || face < 0) {
        return false;
    }

    intersection = {distance, face, origin + direction * distance};
    return true;
}

inline PhotonBox createPhotonBox(const glm::mat4& model,
                                 int firstCausticLayer,
                                 float halfExtent,
                                 float photonCellArea,
                                 int mapResolution)
{
    const glm::mat3 linearTransform(model);
    const float edgeLength = 2.0F * halfExtent;
    const glm::vec3 localEdges[] = {
        {0.0F, edgeLength, 0.0F},
        {0.0F, 0.0F, edgeLength},
        {edgeLength, 0.0F, 0.0F}
    };
    const std::array<float, 6> faceAreas = {
        glm::length(glm::cross(linearTransform * localEdges[0], linearTransform * localEdges[1])),
        glm::length(glm::cross(linearTransform * localEdges[0], linearTransform * localEdges[1])),
        glm::length(glm::cross(linearTransform * localEdges[2], linearTransform * localEdges[1])),
        glm::length(glm::cross(linearTransform * localEdges[2], linearTransform * localEdges[1])),
        glm::length(glm::cross(linearTransform * localEdges[2], linearTransform * localEdges[0])),
        glm::length(glm::cross(linearTransform * localEdges[2], linearTransform * localEdges[0]))
    };

    std::array<float, 6> pointSizes{};
    for (std::size_t face = 0; face < pointSizes.size(); ++face) {
        pointSizes[face] = std::max(
            3.0F,
            std::sqrt(photonCellArea) * static_cast<float>(mapResolution)
                / std::sqrt(faceAreas[face]) * 1.2F
        );
    }

    return {
        glm::inverse(model),
        halfExtent,
        firstCausticLayer,
        faceAreas,
        pointSizes
    };
}

inline std::vector<std::vector<PhotonHit>> tracePhotons(
    float time,
    const std::vector<PhotonBox>& boxes,
    int layerCount,
    float waterHalfExtent,
    float floorHeight,
    int photonGridSubdivisions,
    int mapResolution,
    float waveAmplitude,
    const glm::vec3& lightDirection)
{
    std::vector<std::vector<PhotonHit>> hits(static_cast<std::size_t>(layerCount));
    const float spacing = (2.0F * waterHalfExtent)
        / static_cast<float>(photonGridSubdivisions);
    const float photonCellArea = spacing * spacing;
    const glm::vec3 light = glm::normalize(lightDirection);
    const float floorArea = 4.0F * waterHalfExtent * waterHalfExtent;
    const float floorPointSize = std::max(
        3.0F,
        spacing * static_cast<float>(mapResolution) / (2.0F * waterHalfExtent) * 1.2F
    );

    for (int row = 0; row < photonGridSubdivisions; ++row) {
        for (int column = 0; column < photonGridSubdivisions; ++column) {
            const glm::vec2 gridPosition(
                -waterHalfExtent + spacing * static_cast<float>(column),
                -waterHalfExtent + spacing * static_cast<float>(row)
            );
            const detail::WaveSample wave = detail::evaluateWave(gridPosition, time, waveAmplitude);
            const glm::vec3 normal = glm::normalize(glm::cross(wave.tangentZ, wave.tangentX));
            const float incidentCosine = glm::dot(normal, light);
            if (incidentCosine <= 0.0F) {
                continue;
            }

            const glm::vec3 origin = glm::vec3(gridPosition.x, 0.0F, gridPosition.y)
                + wave.displacement;
            const glm::vec3 direction = glm::refract(-light, normal, 0.8F / 1.333F);
            if (direction.y >= -0.0001F) {
                continue;
            }

            const float photonFlux = incidentCosine * photonCellArea
                * glm::length(glm::cross(wave.tangentX, wave.tangentZ));
            float closestDistance = std::numeric_limits<float>::infinity();
            int hitLayer = -1;
            glm::vec2 hitUv(0.0F);
            float hitEnergy = 0.0F;
            float hitPointSize = 1.0F;

            const float floorDistance = (floorHeight - origin.y) / direction.y;
            if (floorDistance > 0.0001F) {
                const glm::vec3 floorPosition = origin + direction * floorDistance;
                if (std::abs(floorPosition.x) <= waterHalfExtent
                    && std::abs(floorPosition.z) <= waterHalfExtent) {
                    closestDistance = floorDistance;
                    hitLayer = 0;
                    hitUv = {
                        (floorPosition.x + waterHalfExtent) / (2.0F * waterHalfExtent),
                        (floorPosition.z + waterHalfExtent) / (2.0F * waterHalfExtent)
                    };
                    hitEnergy = photonFlux * static_cast<float>(mapResolution * mapResolution)
                        / floorArea;
                    hitPointSize = floorPointSize;
                }
            }

            for (const PhotonBox& box : boxes) {
                const glm::vec3 localOrigin = glm::vec3(
                    box.worldToLocal * glm::vec4(origin, 1.0F)
                );
                const glm::vec3 localDirection = glm::mat3(box.worldToLocal) * direction;
                BoxIntersection intersection{};
                if (!intersectBox(localOrigin, localDirection, box.halfExtent, intersection)
                    || intersection.distance >= closestDistance) {
                    continue;
                }

                const std::size_t face = static_cast<std::size_t>(intersection.face);
                const float faceArea = box.faceAreas[face];
                if (faceArea <= 0.0F) {
                    continue;
                }

                closestDistance = intersection.distance;
                hitLayer = box.firstCausticLayer + intersection.face;
                hitUv = detail::projectToFace(
                    intersection.localPosition,
                    box.halfExtent,
                    intersection.face
                );
                hitEnergy = photonFlux * static_cast<float>(mapResolution * mapResolution)
                    / faceArea;
                hitPointSize = box.facePointSizes[face];
            }

            if (hitLayer >= 0 && hitLayer < layerCount) {
                hits[static_cast<std::size_t>(hitLayer)].push_back({
                    glm::clamp(hitUv, glm::vec2(0.0F), glm::vec2(1.0F)),
                    hitEnergy,
                    hitPointSize
                });
            }
        }
    }
    return hits;
}

} // namespace water_caustics::render
