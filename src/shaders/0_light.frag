#version 450
in vec2 vTexCoord;

uniform vec3 uCameraPos;
uniform vec3 uLightDir;
uniform vec4 uLightColor;
uniform float uLightIntensity;

const vec3  LAMP_POSITION  = vec3(2.5, 0.5, 3.0);   // above the river
const vec3  LAMP_COLOR     = vec3(1.0, 0.71, 0.2);   // warm orange
const float LAMP_RADIUS    = 5.0;
const float LAMP_INTENSITY = 1.0;

layout(location = 0)out vec4 outScreenColor;
layout(location = 1) uniform mat4 uView;
layout(location = 2) uniform mat4 uProjection;
layout(location = 3) uniform mat4 uLightSpaceMatrix;

layout(binding = 0) uniform sampler2D uColorTexture;
layout(binding = 1) uniform sampler2D uNormalTexture;
layout(binding = 2) uniform sampler2D uDepthTexture;
layout(binding = 3) uniform sampler2DShadow uShadowMap;


vec3 ReconstructWorldPosition(vec2 pTexCoord, float pDepth)
{
    float zNDC = pDepth * 2.0 - 1.0;
    vec4 clipPos = vec4(pTexCoord * 2.0 - 1.0, zNDC, 1.0);
    vec4 worldPos = inverse(uProjection * uView) * clipPos;
    return worldPos.xyz / worldPos.w;
}

float CalculateShadowPCF(vec3 pPosLightSpace, vec3 pNormal, vec3 pLightDir, float sampleNumber, vec3 pWorldPosition)
{
    float shadow = 0.0;
    vec3 projectedPosition = pPosLightSpace * 0.5 + 0.5;
    float visibility = 0.0;

    if(projectedPosition.z < 0.0)
        return 0.0;

    if(projectedPosition.z > 1.0)
        return 0.0;

    vec2 texelSize = 1.0 / textureSize(uShadowMap, 0);
    float bias = max(
        0.05 * (1.0 - dot(pNormal, pLightDir)),
        0.005
    );
    // Poisson disk sampling 
    // https://www.opengl-tutorial.org/intermediate-tutorials/tutorial-16-shadow-mapping/#poisson-sampling
    const vec2 poissonDisk[16] = vec2[](
    vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
    vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
    vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
    vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590),
    vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790)
    );

    float angle = fract(sin(dot(pWorldPosition.xz, vec2(12.9898, 78.233))) * 43758.5453) * 6.283185;
    mat2 rot = mat2(cos(angle), -sin(angle), sin(angle), cos(angle));
    float spread = 2.5;
    
    for (int i=0;i<sampleNumber;++i)
    {
        vec2 offset = rot * poissonDisk[i] * texelSize * spread;
        visibility = texture(uShadowMap, vec3(projectedPosition.xy + offset, projectedPosition.z-bias))   ;
        shadow+=1-visibility;
    }

    return clamp(shadow / sampleNumber, 0.0, 1.0);
}

void main()
{
    float lDepth = texture(uDepthTexture, vTexCoord).r;
    if(lDepth>= 1.0)
    {
        outScreenColor = texture(uColorTexture, vTexCoord);
        return;
    }
    vec3 normal = normalize(texture(uNormalTexture, vTexCoord).xyz);
    vec3 lightDir = -normalize(uLightDir);

    vec4 lWorldPosition = vec4(ReconstructWorldPosition(vTexCoord, lDepth), 1.0);
    vec4 lVertPosLightSpace = uLightSpaceMatrix * lWorldPosition;
    
    float shadow = CalculateShadowPCF(
        lVertPosLightSpace.xyz,
        normal,
        lightDir,
        16.0,
        lWorldPosition.xyz
    );
    float diffuse = max(dot(normal, lightDir), 0.0);

    vec4 roughnessVec = texture(uNormalTexture, vTexCoord);
    float lRoughness = roughnessVec.w;
    float specularRoughness = 1.0 - clamp(lRoughness, 0.0, 1.0);
    vec3 viewDir = normalize(uCameraPos - lWorldPosition.xyz);
    vec3 halfVector = normalize(lightDir + viewDir);
    float specular = pow(
        max(dot(normal, halfVector), 0.0),
        specularRoughness * 128.0
    );
    vec4 lColor = texture(uColorTexture, vTexCoord);
    const float ambient = 0.25;
    vec3 litColor = lColor.rgb *
        (((1.0 - shadow) * (specular + diffuse) *
          uLightIntensity * uLightColor.rgb) + ambient);

    // LAMP 
    vec3 surafecToLamp = LAMP_POSITION - lWorldPosition.xyz;
    float lampDistance = length(surafecToLamp);
    vec3 lampDirection = surafecToLamp / lampDistance;
    float lampFade = clamp(1.0 - (lampDistance / LAMP_RADIUS), 0.0, 1.0);
    float lampDiffuse = max(dot(normal, lampDirection), 0.0);
    vec3 lampLitColor = lColor.rgb * (lampDiffuse * LAMP_INTENSITY * LAMP_COLOR.rgb * lampFade);

    litColor += lampLitColor;

    outScreenColor = vec4(litColor, lColor.a);
}