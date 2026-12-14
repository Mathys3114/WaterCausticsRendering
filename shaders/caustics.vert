#version 330 core

layout (location = 0) in vec3 position;

uniform mat4 model;
uniform mat3 normalMatrix;
uniform float time;
uniform float waveAmplitude;
uniform vec3 lightDirection;
uniform float refractiveIndexRatio;
uniform vec3 receiverOrigin;
uniform vec3 receiverAxisU;
uniform vec3 receiverAxisV;
uniform vec2 receiverExtent;
uniform vec3 occluderMin;
uniform vec3 occluderMax;
uniform float surfaceCellArea;
uniform float pointSize;
uniform float lightIntensity;

out float photonFlux;

#include "wave.glsl"

bool rayIntersectsOccluder(vec3 origin, vec3 direction, out float hitDistance)
{
    float nearDistance = 0.0;
    float farDistance = 1e20;

    for (int axis = 0; axis < 3; ++axis) {
        if (abs(direction[axis]) < 0.000001) {
            if (origin[axis] < occluderMin[axis] || origin[axis] > occluderMax[axis]) {
                return false;
            }
        } else {
            float firstIntersection = (occluderMin[axis] - origin[axis]) / direction[axis];
            float secondIntersection = (occluderMax[axis] - origin[axis]) / direction[axis];
            nearDistance = max(nearDistance, min(firstIntersection, secondIntersection));
            farDistance = min(farDistance, max(firstIntersection, secondIntersection));
        }
    }

    hitDistance = nearDistance;
    return nearDistance <= farDistance && farDistance > 0.0;
}

void main()
{
    WaveSample wave = evaluateWave(position.xz, time, waveAmplitude);
    vec3 displacedPosition = position + wave.displacement;
    vec3 objectNormal = normalize(cross(wave.tangentZ, wave.tangentX));

    vec4 worldPositionHomogeneous = model * vec4(displacedPosition, 1.0);
    vec3 worldPosition = worldPositionHomogeneous.xyz;
    vec3 worldNormal = normalize(normalMatrix * objectNormal);
    vec3 worldTangentX = mat3(model) * wave.tangentX;
    vec3 worldTangentZ = mat3(model) * wave.tangentZ;

    vec3 light = normalize(lightDirection);
    float incidentCosine = max(dot(worldNormal, light), 0.0);
    vec3 incident = -light;
    vec3 transmitted = refract(incident, worldNormal, refractiveIndexRatio);

    if (incidentCosine <= 0.0 || transmitted.y >= -0.0001) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    float distanceToOccluder;
    if (rayIntersectsOccluder(worldPosition, light, distanceToOccluder)) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    if (any(lessThanEqual(receiverExtent, vec2(0.0)))) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    vec3 receiverNormal = normalize(cross(receiverAxisV, receiverAxisU));
    float receiverDenominator = dot(transmitted, receiverNormal);
    if (abs(receiverDenominator) < 0.0001) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    float distanceToReceiver = dot(receiverOrigin - worldPosition, receiverNormal)
        / receiverDenominator;
    if (distanceToReceiver <= 0.0001) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    if (rayIntersectsOccluder(worldPosition, transmitted, distanceToOccluder)
        && distanceToOccluder < distanceToReceiver - 0.0001) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    vec3 receiverPosition = worldPosition + distanceToReceiver * transmitted;
    vec3 receiverRelativePosition = receiverPosition - receiverOrigin;
    vec2 uv = vec2(
        dot(receiverRelativePosition, receiverAxisU) / receiverExtent.x,
        dot(receiverRelativePosition, receiverAxisV) / receiverExtent.y
    );

    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 0.0;
        photonFlux = 0.0;
        return;
    }

    float surfaceAreaScale = length(cross(worldTangentX, worldTangentZ));
    photonFlux = lightIntensity * incidentCosine * surfaceCellArea * surfaceAreaScale;
    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
    gl_PointSize = pointSize;
}
