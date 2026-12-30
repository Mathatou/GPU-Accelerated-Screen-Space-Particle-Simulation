#version 450
in vec3 vNormal;
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outNormalRoughness;

uniform vec4 uColor;
uniform float uRoughness;


void main()
{
    vec3 normal = normalize(vNormal);
    outNormalRoughness = vec4(normal, uRoughness);
    outColor = uColor;
}