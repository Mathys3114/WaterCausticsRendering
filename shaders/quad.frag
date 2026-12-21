#version 330 core

in vec3 worldPosition;
in vec3 worldNormal;
in vec3 localPosition;
in vec3 localNormal;

uniform vec3 lightDirection;
uniform vec3 cameraPosition;
uniform vec3 surfaceColor;
uniform float surfaceOpacity;
uniform float specularStrength;
uniform float causticStrength;
uniform sampler2DArray causticsMap;
uniform bool useVertexNormals;
uniform int causticObjectLayer;
uniform vec2 causticFloorOrigin;
uniform vec2 causticFloorExtent;

out vec4 fragmentColor;

void main()
{
    const vec3 specularColor = vec3(0.75, 0.9, 1.0);

    vec3 normal = normalize(worldNormal);
    vec3 light = normalize(lightDirection);
    vec3 viewDirection = normalize(cameraPosition - worldPosition);
    vec3 halfwayDirection = normalize(light + viewDirection);

    float diffuse = max(dot(normal, light), 0.0);
    float specular = pow(max(dot(normal, halfwayDirection), 0.0), 64.0);
    vec3 color = surfaceColor * (0.2 + 0.8 * diffuse)
        + specularColor * (specularStrength * specular);

    if (causticStrength > 0.0) {
        vec2 uv;
        int layer;
        if (useVertexNormals) {
            vec3 faceNormal = normalize(localNormal);
            vec3 absoluteNormal = abs(faceNormal);
            if (absoluteNormal.x >= absoluteNormal.y && absoluteNormal.x >= absoluteNormal.z) {
                if (faceNormal.x > 0.0) {
                    layer = causticObjectLayer;
                    uv = vec2(localPosition.z + 0.75, localPosition.y + 0.75) / 1.5;
                } else {
                    layer = causticObjectLayer + 1;
                    uv = vec2(0.75 - localPosition.z, localPosition.y + 0.75) / 1.5;
                }
            } else if (absoluteNormal.y >= absoluteNormal.z) {
                if (faceNormal.y > 0.0) {
                    layer = causticObjectLayer + 2;
                    uv = vec2(localPosition.x + 0.75, localPosition.z + 0.75) / 1.5;
                } else {
                    layer = causticObjectLayer + 3;
                    uv = vec2(localPosition.x + 0.75, 0.75 - localPosition.z) / 1.5;
                }
            } else if (faceNormal.z > 0.0) {
                layer = causticObjectLayer + 4;
                uv = vec2(0.75 - localPosition.x, localPosition.y + 0.75) / 1.5;
            } else {
                layer = causticObjectLayer + 5;
                uv = vec2(localPosition.x + 0.75, localPosition.y + 0.75) / 1.5;
            }
        } else {
            layer = 0;
            uv = (worldPosition.xz - causticFloorOrigin) / causticFloorExtent;
        }

        if (all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)))) {
            float caustics = texture(causticsMap, vec3(uv, float(layer))).r;
            color += vec3(0.72, 0.68, 0.98) * caustics * causticStrength;
        }
    }

    fragmentColor = vec4(color, surfaceOpacity);
}
