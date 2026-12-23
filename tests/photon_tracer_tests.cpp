#include "water_caustics/photon_tracer.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <cassert>
#include <cmath>

namespace {

bool nearlyEqual(float first, float second)
{
    return std::abs(first - second) < 0.0001F;
}

void testEntryFaceAndDistance()
{
    water_caustics::render::BoxIntersection hit{};
    const bool intersects = water_caustics::render::intersectBox(
        {0.0F, 0.0F, 3.0F},
        {0.0F, 0.0F, -1.0F},
        0.75F,
        hit
    );

    assert(intersects);
    assert(hit.face == 4);
    assert(nearlyEqual(hit.distance, 2.25F));
    assert(nearlyEqual(hit.localPosition.z, 0.75F));
}

void testParallelRayMissesBox()
{
    water_caustics::render::BoxIntersection hit{};
    const bool intersects = water_caustics::render::intersectBox(
        {1.0F, 0.0F, 3.0F},
        {0.0F, 0.0F, -1.0F},
        0.75F,
        hit
    );

    assert(!intersects);
}

void testRayStartingInsideUsesExitFace()
{
    water_caustics::render::BoxIntersection hit{};
    const bool intersects = water_caustics::render::intersectBox(
        {0.0F, 0.0F, 0.0F},
        {0.0F, 1.0F, 0.0F},
        0.75F,
        hit
    );

    assert(intersects);
    assert(hit.face == 2);
    assert(nearlyEqual(hit.distance, 0.75F));
}

void testPhotonStopsAtFirstBoxBeforeFloor()
{
    const glm::mat4 model = glm::translate(glm::mat4(1.0F), {0.0F, -1.0F, 0.0F});
    const auto box = water_caustics::render::createPhotonBox(model, 1, 0.75F, 0.04F, 8);
    const auto hits = water_caustics::render::tracePhotons(
        0.0F,
        {box},
        7,
        0.1F,
        -2.0F,
        1,
        8,
        0.0F,
        {0.0F, 1.0F, 0.0F}
    );

    assert(hits[0].empty());
    assert(hits[3].size() == 1);
    assert(hits[3][0].energy > 0.0F);
}

void testGerstnerWaveChangesPhotonDirectionOverTime()
{
    const auto firstWave = water_caustics::render::detail::evaluateWave({1.3F, -0.7F}, 0.0F, 0.2F);
    const auto laterWave = water_caustics::render::detail::evaluateWave({1.3F, -0.7F}, 1.0F, 0.2F);
    const glm::vec3 firstNormal = glm::normalize(glm::cross(firstWave.tangentZ, firstWave.tangentX));
    const glm::vec3 laterNormal = glm::normalize(glm::cross(laterWave.tangentZ, laterWave.tangentX));
    const glm::vec3 light = glm::normalize(glm::vec3(-0.8F, 0.5F, 0.1F));
    const glm::vec3 firstRay = glm::refract(-light, firstNormal, 0.8F / 1.333F);
    const glm::vec3 laterRay = glm::refract(-light, laterNormal, 0.8F / 1.333F);

    assert(glm::length(firstWave.displacement - laterWave.displacement) > 0.001F);
    assert(glm::length(firstRay - laterRay) > 0.0001F);
}

}

int main()
{
    testEntryFaceAndDistance();
    testParallelRayMissesBox();
    testRayStartingInsideUsesExitFace();
    testPhotonStopsAtFirstBoxBeforeFloor();
    testGerstnerWaveChangesPhotonDirectionOverTime();
}
