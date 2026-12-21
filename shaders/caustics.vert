#version 330 core

layout (location = 0) in vec2 receiverUv;
layout (location = 1) in float energyPerTexel;
layout (location = 2) in float splatSize;

out float photonEnergy;
out float photonSize;

void main()
{
    photonEnergy = energyPerTexel;
    photonSize = splatSize;
    gl_Position = vec4(receiverUv * 2.0 - 1.0, 0.0, 1.0);
    gl_PointSize = splatSize;
}
