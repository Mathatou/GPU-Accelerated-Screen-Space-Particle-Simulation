#pragma region Includes
#include "scene.hpp"

#include <geGL/geGL.h>
#include <geGL/StaticCalls.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#pragma endregion

#pragma region Namespace Imports
using namespace ge::gl;
using namespace std;
#pragma endregion

#pragma region Scene Lifecycle
Scene::Scene()
{
}
std::string Scene::LoadShader(const std::string& fileName)
{
    const std::string filePath = shaderFolder + fileName;
    std::ifstream shaderFile(filePath);
    if(!shaderFile.is_open())
    {
        std::cerr << "Failed to open shader file: " << fileName
                << " - at path: " << filePath << std::endl;
        return "";
    }
    std::stringstream fileBuffer;
    fileBuffer << shaderFile.rdbuf();
    return fileBuffer.str();
}

void Scene::Initialise(SDL_Window** pPWindow, SDL_GLContext* pPCtx,
                int width, int height, const char* title)
{
    *pPWindow = SDL_CreateWindow(title, width, height, SDL_WINDOW_OPENGL);
    if(!*pPWindow)
    {
        std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
        return;
    }
    *pPCtx = SDL_GL_CreateContext(*pPWindow);
    if(!*pPCtx)
    {
        std::cerr << "Failed to create OpenGL context: " << SDL_GetError() << std::endl;
        return;
    }
    
    ge::gl::init();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);

    // Create the framebuffer before attaching its color and depth textures.
    geometryBuffer = std::make_shared<Framebuffer>();
    initTextureAndAttach(geometryBuffer, colorTexture, GL_TEXTURE_2D, GL_RGBA8, width, height, GL_COLOR_ATTACHMENT0);
    initTextureAndAttach(geometryBuffer, normalTexture, GL_TEXTURE_2D, GL_RGBA16F, width, height, GL_COLOR_ATTACHMENT1);
    initTextureAndAttach(geometryBuffer, depthTexture, GL_TEXTURE_2D, GL_DEPTH_COMPONENT32, width, height, GL_DEPTH_ATTACHMENT);

    // Create a separate framebuffer for the depth map used in shadow mapping.
    depthMapFBO = std::make_shared<Framebuffer>();
    initTextureAndAttach(depthMapFBO, ShadowMapTexture, GL_TEXTURE_2D, GL_DEPTH_COMPONENT32, 2048, 2048, GL_DEPTH_ATTACHMENT);
    glTextureParameteri(ShadowMapTexture->getId(), GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(ShadowMapTexture->getId(), GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(ShadowMapTexture->getId(), GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTextureParameteri(ShadowMapTexture->getId(), GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTextureParameterfv(ShadowMapTexture->getId(), GL_TEXTURE_BORDER_COLOR, borderColor);
    glTextureParameteri(ShadowMapTexture->getId(), GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTextureParameteri(ShadowMapTexture->getId(), GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

    // Create a other framebuffer for the light pass.
    lightFBO = std::make_shared<Framebuffer>();
    initTextureAndAttach(lightFBO, lightTexture, GL_TEXTURE_2D, GL_RGBA16F, width, height, GL_COLOR_ATTACHMENT0);

    shadowProgram = std::make_shared<Program>(
        std::make_shared<Shader>(GL_VERTEX_SHADER, LoadShader("shadow.vert")),
        std::make_shared<Shader>(GL_FRAGMENT_SHADER, LoadShader("shadow.frag"))
    );
    geometryProgram = std::make_shared<Program>(
        std::make_shared<Shader>(GL_VERTEX_SHADER, LoadShader("0_geometry.vert")),
        std::make_shared<Shader>(GL_FRAGMENT_SHADER, LoadShader("0_geometry.frag"))
    );
    lightProgram = std::make_shared<Program>(
        std::make_shared<Shader>(GL_VERTEX_SHADER, LoadShader("0_display.vert")),
        std::make_shared<Shader>(GL_FRAGMENT_SHADER, LoadShader("0_light.frag"))
    );
    displayProgram = std::make_shared<Program>(
        std::make_shared<Shader>(GL_VERTEX_SHADER, LoadShader("0_display.vert")),
        std::make_shared<Shader>(GL_FRAGMENT_SHADER, LoadShader("0_display.frag"))
    );
    computeProgram = std::make_shared<Program>(
        std::make_shared<Shader>(GL_COMPUTE_SHADER, LoadShader("0_particle.comp"))
    );
    particleProgram = std::make_shared<Program>(
        std::make_shared<Shader>(GL_VERTEX_SHADER, LoadShader("0_particle.vert")),
        std::make_shared<Shader>(GL_FRAGMENT_SHADER, LoadShader("0_particle.frag"))
    );
    emptyVAO = std::make_shared<VertexArray>();
    bIsSceneInitialized = true;
    lCamera = Camera();
}

bool Scene::isSceneInitialized() const
{
    return bIsSceneInitialized;
}

void Scene::initTextureAndAttach(std::shared_ptr<Framebuffer>& framebuffer,
            std::shared_ptr<Texture>& texture,
            GLenum textureTarget,
            GLenum internalFormat,
            int width,
            int height,
            GLenum attachment)
{
    texture = std::make_shared<Texture>(textureTarget, internalFormat, 1, width, height);
    framebuffer->attachTexture(attachment, texture.get());
}

void Scene::DrawGeometry(ge::gl::Program &pProgram, bool pSendUniforms)
{

    float TreeOffsetX = 3.2f;
    float TreeOffsetY = 1.f;
    glm::mat4 model = glm::mat4(1.0f);

    /// Trunk
    if(pSendUniforms)
    {
        pProgram.set4fv("uColor", glm::value_ptr(glm::vec4(0.55, 0.27, 0.07, 1.0)));
        pProgram.set1i("bIsWater", false);
        pProgram.set1f("uRoughness", 0.85f); // Set roughness for the cube
    }
    model = glm::translate(glm::mat4(1.0f), glm::vec3(TreeOffsetX, 0.0f-TreeOffsetY, 0.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();
    model = glm::translate(glm::mat4(1.0f), glm::vec3(TreeOffsetX, 2.0f-TreeOffsetY, 0.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();
    
    /// Leaves
    if(pSendUniforms)
    {
        pProgram.set1f("uRoughness", 0.75f); // Set roughness for the cube
        pProgram.set4fv("uColor", glm::value_ptr(glm::vec4(0.11, 0.32, 0.22, 1.0)));
    }
    model = glm::translate(glm::mat4(1.0f), glm::vec3(TreeOffsetX + 2.0f, 2.0f-TreeOffsetY, 0.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();
    model = glm::translate(glm::mat4(1.0f), glm::vec3(-2.0f+TreeOffsetX, 2.0f-TreeOffsetY, 0.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();
    model = glm::translate(glm::mat4(1.0f), glm::vec3(TreeOffsetX, 2.0f-TreeOffsetY, 2.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();
    model = glm::translate(glm::mat4(1.0f), glm::vec3(TreeOffsetX, 2.0f-TreeOffsetY, -2.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();
    model = glm::translate(glm::mat4(1.0f), glm::vec3(TreeOffsetX, 4.0f-TreeOffsetY, 0.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();

    /// Rotating cube, floating above the left bank. Its faces keep changing direction,
    /// which shows that the drops bounce according to the surface normal.
    if(pSendUniforms)
    {
        pProgram.set1f("uRoughness", 0.6f);
        pProgram.set4fv("uColor", glm::value_ptr(glm::vec4(0.80, 0.25, 0.20, 1.0)));
    }
    const float cubeRotationSpeed = glm::radians(45.0f); // One full turn every 8 seconds
    // A corner is sqrt(3) = 1.73 from the center, so the cube never goes below y = -0.73 (top of the bank: -1.25)
    model = glm::translate(glm::mat4(1.0f), rotatingCubeCenter);
    model = glm::rotate(model, GetTime() * cubeRotationSpeed, glm::vec3(1.0f, 1.0f, 0.0f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DCube();

    /// Water plane
    if(pSendUniforms)
    {
        // rgb(169, 225, 253)
        pProgram.set4fv("uColor", glm::value_ptr(glm::vec4(0.66, 0.88, 1.0, 1.0)));
        pProgram.set1i("bIsWater", true);
        pProgram.set1f("uRoughness", 0.05f); // Set roughness for the plane
        pProgram.set1f("iTime", GetTime());
    }
    model = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.2f, 0.7f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DWater();

    /// Ground plane
    if(pSendUniforms)
    {
        // rgb(143, 105, 35)
        pProgram.set4fv("uColor", glm::value_ptr(glm::vec4(0.56, 0.41, 0.14, 1.0)));
        pProgram.set1i("bIsWater", false);
        pProgram.set1f("uRoughness", 0.9f); // Set roughness for the plane
    }
    model = glm::translate(glm::mat4(1.0f), glm::vec3(-7.0f, .0f, 0.7f));
    model = glm::scale(model, glm::vec3(.50f, 2.5f, 1.1f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DPlane();

    model = glm::translate(glm::mat4(1.0f), glm::vec3(7.0f, .0f, 0.7f));
    model = glm::scale(model, glm::vec3(.50f, 2.5f, 1.1f));
    pProgram.setMatrix4fv("uModel", glm::value_ptr(model));
    Draw3DPlane();
}

void Scene::onResize(int height, int width)
{
    // Update the scene's internal state when the window is resized
    initTextureAndAttach(geometryBuffer, colorTexture, GL_TEXTURE_2D, GL_RGBA8, width, height, GL_COLOR_ATTACHMENT0);
    initTextureAndAttach(geometryBuffer, normalTexture, GL_TEXTURE_2D, GL_RGBA16F, width, height, GL_COLOR_ATTACHMENT1);
    initTextureAndAttach(geometryBuffer, depthTexture, GL_TEXTURE_2D, GL_DEPTH_COMPONENT32, width, height, GL_DEPTH_ATTACHMENT);
    initTextureAndAttach(lightFBO, lightTexture, GL_TEXTURE_2D, GL_RGBA16F, width, height, GL_COLOR_ATTACHMENT0);
    lCamera.Update(); // Update camera matrices if necessary
}

void Scene::Cleanup(SDL_Window* pWindow, SDL_GLContext pCtx)
{
    geometryBuffer.reset();
    depthMapFBO.reset();
    colorTexture.reset();
    normalTexture.reset();
    depthTexture.reset();
    ShadowMapTexture.reset();
    geometryProgram.reset();
    displayProgram.reset();
    computeProgram.reset();
    particleProgram.reset();
    shadowProgram.reset();
    lightProgram.reset();
    lightFBO.reset();
    lightTexture.reset();
    gParticleSSBO.reset();
    planeVAO.reset();
    waterVAO.reset();
    emptyVAO.reset();
    cubeVAO.reset();
    cubeVBO.reset();
    planeVBO.reset();
    waterVBO.reset();
    visibleSSBO.reset();
    drawCommandBuffer.reset();
    SDL_GL_DestroyContext(pCtx);
    SDL_DestroyWindow(pWindow);
}

#pragma endregion
#pragma region Geometry

void Scene::InitCube()
{
    // 36 sommets : 3 floats pour la position, 3 floats pour la normale
    std::vector<float> vertices = {
        // Face Arrière (Z = -1)
        -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f,
         1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f,
         1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f,
         1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f,
        -1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f,

        // Face Avant (Z = 1)
        -1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f,
         1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f,
         1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f,
         1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f,
        -1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f,
        -1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f,

        // Face Gauche (X = -1)
        -1.0f,  1.0f,  1.0f, -1.0f,  0.0f,  0.0f,
        -1.0f, -1.0f, -1.0f, -1.0f,  0.0f,  0.0f,
        -1.0f,  1.0f, -1.0f, -1.0f,  0.0f,  0.0f,
        -1.0f, -1.0f, -1.0f, -1.0f,  0.0f,  0.0f,
        -1.0f,  1.0f,  1.0f, -1.0f,  0.0f,  0.0f,
        -1.0f, -1.0f,  1.0f, -1.0f,  0.0f,  0.0f,

        // Face Droite (X = 1)
         1.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,
         1.0f,  1.0f, -1.0f,  1.0f,  0.0f,  0.0f,
         1.0f, -1.0f, -1.0f,  1.0f,  0.0f,  0.0f,
         1.0f, -1.0f, -1.0f,  1.0f,  0.0f,  0.0f,
         1.0f, -1.0f,  1.0f,  1.0f,  0.0f,  0.0f,
         1.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f,

        // Face Bas (Y = -1)
        -1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f,
         1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f,
         1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f,
         1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f,
        -1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f,
        -1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f,

        // Face Haut (Y = 1)
        -1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f,
         1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f,
         1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f,
         1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f,
        -1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f,
        -1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f
    };

    cubeVBO = std::make_shared<Buffer>(vertices.size() * sizeof(float), vertices.data());
    cubeVAO = std::make_shared<VertexArray>();
    cubeVAO->addAttrib(cubeVBO, 0, 3, GL_FLOAT, 6 * sizeof(float), 0);
    cubeVAO->addAttrib(cubeVBO, 1, 3, GL_FLOAT, 6 * sizeof(float), 3 * sizeof(float));
}

void Scene::InitPlane()
{
    // Pavé rectangulaire : largeur X = 20, profondeur Z = 10, épaisseur Y = 0.4.
    // Chaque sommet contient une position et une normale.
    const std::vector<float> vertices = {
        // Face supérieure
         10.0f, -0.5f,  5.0f, 0.0f,  1.0f, 0.0f,
        -10.0f, -0.5f,  5.0f, 0.0f,  1.0f, 0.0f,
        -10.0f, -0.5f, -5.0f, 0.0f,  1.0f, 0.0f,
         10.0f, -0.5f,  5.0f, 0.0f,  1.0f, 0.0f,
        -10.0f, -0.5f, -5.0f, 0.0f,  1.0f, 0.0f,
         10.0f, -0.5f, -5.0f, 0.0f,  1.0f, 0.0f,

        // Face inférieure
         10.0f, -0.9f, -5.0f, 0.0f, -1.0f, 0.0f,
        -10.0f, -0.9f, -5.0f, 0.0f, -1.0f, 0.0f,
        -10.0f, -0.9f,  5.0f, 0.0f, -1.0f, 0.0f,
         10.0f, -0.9f, -5.0f, 0.0f, -1.0f, 0.0f,
        -10.0f, -0.9f,  5.0f, 0.0f, -1.0f, 0.0f,
         10.0f, -0.9f,  5.0f, 0.0f, -1.0f, 0.0f,

        // Face avant (Z positif)
        -10.0f, -0.5f, 5.0f, 0.0f, 0.0f,  1.0f,
         10.0f, -0.5f, 5.0f, 0.0f, 0.0f,  1.0f,
         10.0f, -0.9f, 5.0f, 0.0f, 0.0f,  1.0f,
         10.0f, -0.9f, 5.0f, 0.0f, 0.0f,  1.0f,
        -10.0f, -0.9f, 5.0f, 0.0f, 0.0f,  1.0f,
        -10.0f, -0.5f, 5.0f, 0.0f, 0.0f,  1.0f,

        // Face arrière (Z négatif)
         10.0f, -0.5f, -5.0f, 0.0f, 0.0f, -1.0f,
        -10.0f, -0.9f, -5.0f, 0.0f, 0.0f, -1.0f,
         10.0f, -0.9f, -5.0f, 0.0f, 0.0f, -1.0f,
        -10.0f, -0.9f, -5.0f, 0.0f, 0.0f, -1.0f,
         10.0f, -0.5f, -5.0f, 0.0f, 0.0f, -1.0f,
        -10.0f, -0.5f, -5.0f, 0.0f, 0.0f, -1.0f,

        // Face gauche (X négatif)
        -10.0f, -0.5f, -5.0f, -1.0f, 0.0f, 0.0f,
        -10.0f, -0.9f,  5.0f, -1.0f, 0.0f, 0.0f,
        -10.0f, -0.5f,  5.0f, -1.0f, 0.0f, 0.0f,
        -10.0f, -0.5f, -5.0f, -1.0f, 0.0f, 0.0f,
        -10.0f, -0.9f, -5.0f, -1.0f, 0.0f, 0.0f,
        -10.0f, -0.9f,  5.0f, -1.0f, 0.0f, 0.0f,

        // Face droite (X positif)
         10.0f, -0.5f,  5.0f, 1.0f, 0.0f, 0.0f,
         10.0f, -0.9f,  5.0f, 1.0f, 0.0f, 0.0f,
         10.0f, -0.9f, -5.0f, 1.0f, 0.0f, 0.0f,
         10.0f, -0.9f, -5.0f, 1.0f, 0.0f, 0.0f,
         10.0f, -0.5f, -5.0f, 1.0f, 0.0f, 0.0f,
         10.0f, -0.5f,  5.0f, 1.0f, 0.0f, 0.0f,
    };

    
    planeVBO = std::make_shared<Buffer>(vertices.size() * sizeof(float), vertices.data());
    planeVAO = std::make_shared<VertexArray>();
    planeVAO->addAttrib(planeVBO, 0, 3, GL_FLOAT, 6 * sizeof(float), 0);
    planeVAO->addAttrib(planeVBO, 1, 3, GL_FLOAT, 6 * sizeof(float), 3 * sizeof(float));
}

void Scene::InitWater()
{
    std::vector<float> vertices;
    const float step = 0.25f;
    const float yTop = -0.5f;
    const float yBottom = -1.15f; // Controls the thickness of the river

    // Top surface: a grid, so that the vertex shader has enough points to draw the waves
    for(int i = 0; i < 80; ++i)
    {
        for(int j = 0; j < 40; ++j)
        {
            float x0 = -10.0f + i * step;   // left side of the square
            float x1 = x0 + step;           // right side
            // same idea for z0 and z1, starting at -5
            float z0 = -5.0f + j * step;    // bottom side of the square
            float z1 = z0 + step;           // top side
            // then push the 6 vertices: position + normal
            vertices.insert(vertices.end(), {
                x0, yTop, z0, 0.0f, 1.0f, 0.0f,
                x1, yTop, z0, 0.0f, 1.0f, 0.0f,
                x1, yTop, z1, 0.0f, 1.0f, 0.0f,

                x1, yTop, z1, 0.0f, 1.0f, 0.0f,
                x0, yTop, z1, 0.0f, 1.0f, 0.0f,
                x0, yTop, z0, 0.0f, 1.0f, 0.0f
            });
        }
    }

    // Front (z = 5) and back (z = -5) faces. The left and right sides are hidden inside the banks.
    // They use the same x steps as the grid, so their top edge follows the waves without gaps.
    for(const float side : {1.0f, -1.0f})
    {
        const float z = 5.0f * side;
        for(int i = 0; i < 80; ++i)
        {
            const float x0 = -10.0f + i * step;
            const float x1 = x0 + step;
            vertices.insert(vertices.end(), {
                x0, yBottom, z, 0.0f, 0.0f, side,
                x1, yBottom, z, 0.0f, 0.0f, side,
                x1, yTop,    z, 0.0f, 0.0f, side,

                x1, yTop,    z, 0.0f, 0.0f, side,
                x0, yTop,    z, 0.0f, 0.0f, side,
                x0, yBottom, z, 0.0f, 0.0f, side
            });
        }
    }

    waterVertexCount = static_cast<int>(vertices.size() / 6); // 6 floats per vertex
    waterVBO = std::make_shared<Buffer>(vertices.size() * sizeof(float), vertices.data());
    waterVAO = std::make_shared<VertexArray>();
    waterVAO->addAttrib(waterVBO, 0, 3, GL_FLOAT, 6 * sizeof(float), 0);
    waterVAO->addAttrib(waterVBO, 1, 3, GL_FLOAT, 6 * sizeof(float), 3 * sizeof(float));
}


#pragma endregion
#pragma region Particles

/// @brief Initializes a specified number of particles with random properties 
/// (position, velocity, lifetime, size, color) and adds them to the particle vector. 
void Scene::InitParticle(int pNumber)
{
    if(pNumber <= 0 || pNumber > 1000000) // Limit to 1 million particles for performance
    {
        std::cerr << "Invalid number of particles: " << pNumber << ". Must be between 1 and 1,000,000." << std::endl;
        return;
    }
    // Implementation for initializing particles
    for(int i = 0; i < pNumber; ++i)
    {
        glm::vec3 lPosition = glm::vec3(
            static_cast<float>(rand()) / RAND_MAX * 10.0f - 5.0f,
            static_cast<float>(rand()) / RAND_MAX * 10.0f - 5.0f,
            static_cast<float>(rand()) / RAND_MAX * 10.0f - 5.0f);
        glm::vec3 lVelocity = glm::vec3(
            static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f,
            static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f,
            static_cast<float>(rand()) / RAND_MAX * 2.0f - 1.0f);
        float lLifetime = static_cast<float>(rand()) / RAND_MAX + 1.0f; // Lifetime between 1 and 2 seconds
        float lSize = static_cast<float>(rand()) / RAND_MAX * 0.2f + 0.1f; // Size between 0.1 and 0.3
        glm::vec4 lColor = glm::vec4(SceneParameters().particleColor, 1.0f);
        lParticles.push_back(Particle(lPosition, lVelocity, lLifetime, lSize, lColor));
    }
    InitParticleBuffer();
    
}


void Scene::InitParticleBuffer()
{
    if(lParticles.empty())
    {
        std::cerr << "No particles to initialize in the buffer." << std::endl;
        return;
    }

    // Create a buffer large enough to hold all particles
    // GL_DYNAMIC_DRAW : The data store contents will be modified repeatedly and used many times. 
    gParticleSSBO = std::make_shared<Buffer>(lParticles.size() * sizeof(Particle), lParticles.data(), GL_DYNAMIC_DRAW);
    gParticleSSBO->bindBase(GL_SHADER_STORAGE_BUFFER, 0); // Bind to binding point 0
    visibleSSBO = std::make_shared<Buffer>(lParticles.size() * sizeof(int), nullptr, GL_DYNAMIC_DRAW);
    drawCommandBuffer = std::make_shared<Buffer>(4 * sizeof(GLuint), nullptr, GL_DYNAMIC_DRAW);
}

#pragma endregion
#pragma region Rendering
void Scene::Draw3DCube()
{
    cubeVAO->bind();
    glDrawArrays(GL_TRIANGLES, 0, 36);
    cubeVAO->unbind();
}

void Scene::Draw3DPlane()
{
    planeVAO->bind();
    glDrawArrays(GL_TRIANGLES, 0, 36);
    planeVAO->unbind();
}

void Scene::Draw3DWater()
{
    waterVAO->bind();
    glDrawArrays(GL_TRIANGLES, 0, waterVertexCount);
    waterVAO->unbind();
}

void Scene::DrawParticles(glm::mat4 const& view, 
    glm::mat4 const& projection,
    glm::mat4 const& model,
    int pActiveParticleCount
)
{
    particleProgram->use();
    // Set the view matrix for the particle shader
    // LookAt : Camera -- Center -- Up
    particleProgram->setMatrix4fv("uView",glm::value_ptr(view));
    particleProgram->setMatrix4fv("uProjection",glm::value_ptr(projection));
    particleProgram->setMatrix4fv("uModel",glm::value_ptr(model));
    // particleProgram->set1i("uActiveParticleCount", pActiveParticleCount);
    emptyVAO->bind();
    glDrawArrays(GL_LINES, 0, pActiveParticleCount*2); // Each particle is represented by a line segment (2 vertices)
    emptyVAO->unbind();
}


/// @brief Draw the 3D scene, including the cube, plane, and particles. 
/// Updates particle states and resets them if they are no longer alive. 
void Scene::DrawScene(int windowWidth, int windowHeight, const SceneParameters& parameters)
{
    // glm::mat4 model = glm::rotate(glm::mat4(1.0f),
    //     static_cast<float>(SDL_GetTicks()) / 1000.0f * glm::radians(50.0f),
    //     glm::vec3(0.5f, 1.0f, 0.0f));
    // const glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 5.0f),
    //     glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    uFrameCounter++;
    glm::mat4 view = glm::mat4(1.0f);
    lCamera.Update();
    view = lCamera.GetViewMatrix(view);
    const glm::mat4 projection = glm::perspective(glm::radians(45.0f),
        static_cast<float>(windowWidth) / static_cast<float>(windowHeight), 0.1f, 100.0f);

    // ====== DEPTH PASS ======    
    depthMapFBO->bind();
    depthMapFBO->drawBuffers(GL_NONE);
    shadowProgram->use();
    glViewport(0, 0, 2048, 2048);
    glClear(GL_DEPTH_BUFFER_BIT);

    const glm::vec3 lightDir = glm::length(parameters.lightDirection) > 0.0001f
        ? glm::normalize(parameters.lightDirection)
        : glm::vec3(0.0f, -1.0f, 0.0f);
    glm::vec3 sceneCenter = glm::vec3(0.0f,0.0f,0.0f);    
    glm::vec3 lightPos = sceneCenter - lightDir * 25.0f; // Position the light source away from the scene center

    glm::mat4 lightView = glm::lookAt(lightPos, 
        sceneCenter, 
        glm::vec3(0.0f, 1.0f, 0.0f)
    );
    float orthoSize = 20.0f; // Adjust this value based on the scene size
    glm::mat4 orthographicProjectionMatrix = glm::ortho(-orthoSize, orthoSize, -orthoSize, orthoSize, 0.1f, 50.0f);
    glm::mat4 lightSpaceMatrix = orthographicProjectionMatrix * lightView;
    shadowProgram->setMatrix4fv("uLightSpaceMatrix", glm::value_ptr(lightSpaceMatrix));
    // Inside depth pass, we only need to render the geometry to the depth buffer, so we don't need to send color information.
    DrawGeometry(*shadowProgram);
    depthMapFBO->unbind();
    glViewport(0, 0, windowWidth, windowHeight);

    // ====== PARTICLE COMPUTE PASS ======
    gParticleSSBO->bindBase(GL_SHADER_STORAGE_BUFFER, 0);
    computeProgram->use();
    // The compute shader uses this value to advance position and lifetime.
    computeProgram->set1f("uDeltaTime",parameters.deltaTime);
    computeProgram->set1i("uFrameCounter",uFrameCounter);
    computeProgram->setMatrix4fv("uView",glm::value_ptr(view));
    computeProgram->setMatrix4fv("uProjection",glm::value_ptr(projection));
    computeProgram->set3fv("uCameraPos",glm::value_ptr(lCamera.GetPosition()));
    computeProgram->set1i("uHighlightCubeHits", parameters.highlightCubeHits ? 1 : 0);
    computeProgram->set3fv("uCubeCenter", glm::value_ptr(rotatingCubeCenter));
    normalTexture->bind(0);
    colorTexture->bind(1);
    depthTexture->bind(2);
    computeProgram->set1i("uActiveParticleCount", parameters.activeParticleCount);
    computeProgram->set3fv("uParticleColor", glm::value_ptr(parameters.particleColor));
    computeProgram->set1i("uIsColorManual", parameters.isColorManual ? 1 : 0);
    
    visibleSSBO->bindBase(GL_SHADER_STORAGE_BUFFER, 1);
    drawCommandBuffer->bindBase(GL_SHADER_STORAGE_BUFFER, 2);
    DrawCommand command = DrawCommand{0, 1, 0, 0}; // Set the draw command for the compute shader
    drawCommandBuffer->setData(&command, sizeof(command)); // Set the draw command for the compute shader
    // Compute the number of work groups needed based on the number of particles
    const GLuint workGroupCount = static_cast<GLuint>((parameters.activeParticleCount + 255) / 256);
    computeProgram->dispatch(workGroupCount, 1, 1);

    // Ensure that the compute shader has finished writing to the SSBO before rendering
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
    
    glClearColor(0.2f, 0.2f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    // ====== GEOMETRY PASS ======
    geometryBuffer->bind();
    geometryProgram->use();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    geometryBuffer->drawBuffers({GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1});
    geometryProgram->setMatrix4fv("uView", glm::value_ptr(view));
    geometryProgram->setMatrix4fv("uProjection", glm::value_ptr(projection));
    DrawGeometry(*geometryProgram,true);
    geometryBuffer->unbind();


    // ====== LIGHTING PASS ======
    lightFBO->bind();
    lightProgram->use();
    colorTexture->bind(0);
    normalTexture->bind(1);
    depthTexture->bind(2);
    ShadowMapTexture->bind(3);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    lightProgram->setMatrix4fv("uLightSpaceMatrix", glm::value_ptr(lightSpaceMatrix));
    lightProgram->set3fv("uLightDir", glm::value_ptr(lightDir));
    lightProgram->set4fv("uLightColor", glm::value_ptr(parameters.lightColor));
    lightProgram->set1f("uLightIntensity", parameters.lightIntensity);
    lightFBO->drawBuffers(1, GL_COLOR_ATTACHMENT0);
    lightProgram->setMatrix4fv("uView", glm::value_ptr(view));
    lightProgram->setMatrix4fv("uProjection", glm::value_ptr(projection));
    lightProgram->set3fv("uCameraPos", glm::value_ptr(lCamera.GetPosition()));
    emptyVAO->bind();
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    emptyVAO->unbind();
    
    lightFBO->unbind();

    // ====== DISPLAY PASS ======
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    displayProgram->use();
    normalTexture->bind(0);
    lightTexture->bind(1);
    depthTexture->bind(2);
    displayProgram->setMatrix4fv("uView", glm::value_ptr(view));
    displayProgram->setMatrix4fv("uProjection", glm::value_ptr(projection));
    glm::vec3 camPos3D = glm::vec3(lCamera.GetPosition());
    displayProgram->set3fv("uCameraPos",glm::value_ptr(camPos3D));
    emptyVAO->bind();
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    emptyVAO->unbind();
    
    glm::mat4 model = glm::mat4(1.0f);
    
    DrawParticles(view, projection, model, parameters.activeParticleCount);


    #pragma endregion
    
}
