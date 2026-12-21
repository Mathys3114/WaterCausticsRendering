#version 330 core

layout (location = 0) in vec3 position;
layout (location = 1) in vec3 vertexNormal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float time;
uniform mat3 normalMatrix;
uniform float waveAmplitude;
uniform bool useVertexNormals;

out vec3 worldPosition;
out vec3 worldNormal;
out vec3 localPosition;
out vec3 localNormal;

#include "wave.glsl"

void main()
{
    WaveSample wave = evaluateWave(position.xz, time, waveAmplitude);
    vec3 displacedPosition = position + wave.displacement;
    vec3 objectNormal = useVertexNormals
        ? normalize(vertexNormal)
        : normalize(cross(wave.tangentZ, wave.tangentX));

    vec4 worldPositionHomogeneous = model * vec4(displacedPosition, 1.0);
    worldPosition = worldPositionHomogeneous.xyz;
    worldNormal = normalize(normalMatrix * objectNormal);
    localPosition = position;
    localNormal = vertexNormal;
    gl_Position = projection * view * worldPositionHomogeneous;
}
