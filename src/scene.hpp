#pragma once

#include <SDL3/SDL.h>
#include <geGL/geGL.h>
#include <geGL/StaticCalls.h>
#include <string>
#include <memory>
#include "particle.hpp"
#include "camera.hpp"

struct SceneParameters
{
    int activeParticleCount = 1;
    bool isColorManual = false;
    // rgb(95,166,238) in normalized float values 
    glm::vec3 particleColor{95/255.0f, 166/255.0f, 238/255.0f};
    glm::vec3 lightDirection{1.0f, -1.0f, 0.6f};
    glm::vec4 lightColor{1.0f};
    float lightIntensity = 1.0f;
    float deltaTime = 0.0f;
    bool highlightCubeHits = false; // Drops that bounce off the rotating cube turn yellow
};
struct DrawCommand
{
    GLuint count;        // Number of vertices to draw
    GLuint instanceCount; // Number of instances to draw
    GLuint first;        // Starting index in the vertex buffer
    GLuint baseInstance;  // Base instance for instanced rendering
};
class Scene
{
    public:
        /// @brief Creates an empty scene.
        Scene();

        /// @brief Creates the SDL window, OpenGL context, framebuffer, and shader programs.
        void Initialise(SDL_Window** pPWindow, SDL_GLContext* pPCtx,
                        int width, int height, const char* title);
       

        /// @brief Checks if the scene is initialized.
        bool isSceneInitialized() const;

        /// @brief Called when the window is resized.
        void onResize(int height, int width);

        /// @brief Releases the scene graphics resources and destroys the SDL objects.
        void Cleanup(SDL_Window* pWindow, SDL_GLContext pCtx);

        /// @brief Creates the cube vertex and vertex-array objects.
        void InitCube();

        /// @brief Creates the plane vertex and vertex-array objects.
        void InitPlane();
        
        /// @brief Creates the water vertex and vertex-array objects.
        void InitWater();

        /// @brief Creates the requested number of particles.
        void InitParticle(int pNumber);

        /// @brief Initializes the shader storage buffer object (SSBO) for particle data.
        void InitParticleBuffer();

        /// @brief Draws the cube using its configured vertex array.
        void Draw3DCube();

        /// @brief Draws the plane using its configured vertex array.
        void Draw3DPlane();

        /// @brief Draws the water using its configured vertex array.
        void Draw3DWater();

        /// @brief Updates particles and renders the complete scene.
        void DrawScene(int windowWidth, int windowHeight, const SceneParameters& parameters);
        
        Camera lCamera; // Camera object for view and projection matrices

    private:
        /// @brief Initializes a texture with the specified parameters and attaches it to the given framebuffer.
        void initTextureAndAttach(std::shared_ptr<ge::gl::Framebuffer>& framebuffer,
            std::shared_ptr<ge::gl::Texture>& texture,
            GLenum textureTarget,
            GLenum internalFormat,
            int width,
            int height,
            GLenum attachment);

        float GetTime() const
        {
            return static_cast<float>(SDL_GetTicks()) / 1000.0f; // Convert milliseconds to seconds
        }
        void DrawGeometry(ge::gl::Program& pProgram, bool pSendUniforms = false);

        bool bIsSceneInitialized = false;
        const std::string shaderFolder = "../src/shaders/";
        std::shared_ptr<ge::gl::Framebuffer> geometryBuffer;
        std::shared_ptr<ge::gl::Framebuffer> lightFBO;
        std::shared_ptr<ge::gl::Texture> normalTexture;
        std::shared_ptr<ge::gl::Texture> depthTexture;
        std::shared_ptr<ge::gl::Texture> ShadowMapTexture;
        std::shared_ptr<ge::gl::Texture> colorTexture;
        std::shared_ptr<ge::gl::Texture> lightTexture;
        std::shared_ptr<ge::gl::Program> geometryProgram;
        std::shared_ptr<ge::gl::Program> displayProgram;
        std::shared_ptr<ge::gl::Program> computeProgram;
        std::shared_ptr<ge::gl::Program> particleProgram;
        std::shared_ptr<ge::gl::Program> shadowProgram;
        std::shared_ptr<ge::gl::Program> lightProgram;
        std::shared_ptr<ge::gl::Buffer> gParticleSSBO; // Shader Storage Buffer Object for particles
        std::shared_ptr<ge::gl::Buffer> visibleSSBO;
        std::shared_ptr<ge::gl::Buffer> drawCommandBuffer;
        std::shared_ptr<ge::gl::Buffer> cubeVBO;
        std::shared_ptr<ge::gl::Buffer> planeVBO;
        std::shared_ptr<ge::gl::Buffer> waterVBO;
        int waterVertexCount = 0; // Number of vertices in waterVBO
        std::shared_ptr<ge::gl::VertexArray> cubeVAO;
        std::shared_ptr<ge::gl::VertexArray> planeVAO;
        std::shared_ptr<ge::gl::VertexArray> waterVAO;
        std::shared_ptr<ge::gl::VertexArray> emptyVAO;
        std::shared_ptr<ge::gl::Framebuffer> depthMapFBO;
        const glm::vec3 rotatingCubeCenter{-5.0f, 1.0f, 0.0f};
        int uFrameCounter = 0; // Frame counter for time-based updates
        /// @brief Loads a shader source file from the configured shader directory.
        std::string LoadShader(const std::string& fileName);

        /// @brief Reinitializes a particle after its lifetime expires.
        void ResetParticle(Particle& pParticle);
        /// @brief Draws the particles in the scene.
        void DrawParticles(glm::mat4 const& view, 
            glm::mat4 const& projection,
            glm::mat4 const& model,
            int pActiveParticleCount
        );
        std::vector<Particle> lParticles; // Vector to hold particles

};