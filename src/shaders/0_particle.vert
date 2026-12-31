#version 450

layout(location = 0) out vec4 vParticleColor;

struct Particle
{
    vec4 position_lifetime;
    vec4 velocity_size;
    vec4 color; 
};

layout(std430, binding = 0) buffer ParticleBufferData
{
    Particle particles[];
};
layout(std430, binding = 1)readonly buffer VisibleBufferData
{
    uint visibleIndices[];
};

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform int uActiveParticleCount; // Number of active particles

float particleSize = 0.02; // Size of the particle line segment
void main()
{
    uint particleIndex = visibleIndices[gl_VertexID / 2]; // Each particle has 2 vertices (start and end of the line)
    int particleTail = gl_VertexID % 2; // 0 for the start of the line, 1 for the end of the line
    vec3 lPosition = particles[particleIndex].position_lifetime.xyz;
    vec3 lVelocity = particles[particleIndex].velocity_size.xyz;
    
    lPosition -= lVelocity * (float(particleTail) == 0 ? 0.0 : particleSize); // Offset the end of the line by a small amount in the direction of velocity

    vec4 worldPosition = uModel * vec4(lPosition, 1.0);
    gl_Position = uProjection * uView * worldPosition;

    vParticleColor = particles[particleIndex].color;
}