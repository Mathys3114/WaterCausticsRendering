#include "water_caustics/caustics_projection.hpp"

#include <cassert>
#include <cmath>

namespace {

bool nearlyEqual(float first, float second)
{
    return std::abs(first - second) < 0.0001F;
}

void testHorizontalReceiver()
{
    const water_caustics::PlanarCausticsReceiver receiver{
        {-8.0F, -2.5F, -8.0F},
        {1.0F, 0.0F, 0.0F},
        {0.0F, 0.0F, 1.0F},
        {16.0F, 16.0F}
    };

    const glm::vec2 minimumUv = receiver.project({-8.0F, -2.5F, -8.0F});
    const glm::vec2 maximumUv = receiver.project({8.0F, -2.5F, 8.0F});
    const glm::vec3 normal = receiver.normal();

    assert(nearlyEqual(minimumUv.x, 0.0F));
    assert(nearlyEqual(minimumUv.y, 0.0F));
    assert(nearlyEqual(maximumUv.x, 1.0F));
    assert(nearlyEqual(maximumUv.y, 1.0F));
    assert(nearlyEqual(normal.x, 0.0F));
    assert(nearlyEqual(normal.y, 1.0F));
    assert(nearlyEqual(normal.z, 0.0F));
}

void testOrientedReceiver()
{
    const water_caustics::PlanarCausticsReceiver receiver{
        {2.0F, 3.0F, 4.0F},
        {0.0F, 0.0F, 1.0F},
        {0.0F, 1.0F, 0.0F},
        {2.0F, 4.0F}
    };

    const glm::vec2 uv = receiver.project({3.0F, 6.0F, 5.0F});
    const glm::vec3 normal = receiver.normal();

    assert(nearlyEqual(uv.x, 0.5F));
    assert(nearlyEqual(uv.y, 0.75F));
    assert(nearlyEqual(normal.x, 1.0F));
    assert(nearlyEqual(normal.y, 0.0F));
    assert(nearlyEqual(normal.z, 0.0F));
}

}

int main()
{
    testHorizontalReceiver();
    testOrientedReceiver();
}