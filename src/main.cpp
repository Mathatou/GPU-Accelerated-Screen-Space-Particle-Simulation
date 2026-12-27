#pragma region Includes
#include "scene.hpp"

#include <iostream>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"

#include <glm/gtc/type_ptr.hpp>
#include <map>
#include <algorithm>
#pragma endregion
#define WINDOW_WIDTH 1024*2
#define WINDOW_HEIGHT 768*2
#define MAX_PARTICLE_NUMBER 1000000

#pragma region Application State
int windowWidth = WINDOW_WIDTH;
int windowHeight = WINDOW_HEIGHT;
auto lTimer = SDL_GetPerformanceCounter();
auto lFrequency = SDL_GetPerformanceFrequency();
int frameCount = 0;
float FPS = 0.f;
bool HelpWindowOpened = false;
bool isFullScreen = false;
bool isMouseRelative = true;
SceneParameters sceneParameters;
Scene lScene;
std::map<int, bool> keys;
#pragma endregion

#pragma region Event Handling
void HandleEvent(const SDL_Event& pEvent, bool& running)
{
    if(pEvent.type == SDL_EVENT_QUIT)
    {
        running = false;
    }
    if(pEvent.type == SDL_EVENT_KEY_DOWN && pEvent.key.key == SDLK_ESCAPE)
    {
        running = false;
        std::cout << "Escape key pressed. Exiting..." << std::endl;
    }
    if(pEvent.type == SDL_EVENT_KEY_DOWN)
    {
        keys[pEvent.key.key] = true;
        if(pEvent.key.key == SDLK_R)
        {
            lScene.lCamera.Reset();
        }
    }
    if(pEvent.type == SDL_EVENT_KEY_DOWN && pEvent.key.key == SDLK_H)
    {
        std::cout << "Help window opened." << std::endl;
        HelpWindowOpened = !HelpWindowOpened;
    }
    if(pEvent.type == SDL_EVENT_KEY_UP)
    {
        keys[pEvent.key.key] = false;
    }
    if(pEvent.type == SDL_EVENT_KEY_DOWN && pEvent.key.key == SDLK_F11)
    {
        if(isFullScreen)
        {
            std::cout << "Switching to windowed mode." << std::endl;
            isFullScreen = false;
        }
        else
        {
            std::cout << "Switching to fullscreen mode." << std::endl;
            isFullScreen = true;
        }

        Uint32 windowFlags = SDL_GetWindowFlags(SDL_GL_GetCurrentWindow());
        if(windowFlags & SDL_WINDOW_FULLSCREEN)
        {
            SDL_SetWindowFullscreen(SDL_GL_GetCurrentWindow(), 0);
        }
        else
        {
            SDL_SetWindowFullscreen(SDL_GL_GetCurrentWindow(), SDL_WINDOW_FULLSCREEN);
        }
    }
    if(pEvent.type == SDL_EVENT_KEY_DOWN && pEvent.key.key == SDLK_F10)
    {
        sceneParameters.isColorManual = !sceneParameters.isColorManual;
    }
    if(pEvent.type == SDL_EVENT_WINDOW_RESIZED)
    {
        windowWidth = pEvent.window.data1;
        windowHeight = pEvent.window.data2;
        lScene.onResize(windowHeight, windowWidth);
        
        ge::gl::glViewport(0, 0, windowWidth, windowHeight);
    }
    
    #pragma region Camera Controls
    if(pEvent.type == SDL_EVENT_MOUSE_MOTION)
    {
        if(!isMouseRelative)
            return;
        float xoffset = static_cast<float>(pEvent.motion.xrel);
        float yoffset = static_cast<float>(pEvent.motion.yrel);
        lScene.lCamera.OnMouseMove(xoffset, yoffset);
    }
    if(pEvent.type == SDL_EVENT_KEY_DOWN && pEvent.key.key == SDLK_F1)
    {
        SDL_SetWindowRelativeMouseMode(SDL_GL_GetCurrentWindow(), !isMouseRelative); // Switch relative mouse mode
        isMouseRelative = !isMouseRelative;
    }
    if(pEvent.type == SDL_EVENT_MOUSE_WHEEL)
    {
        lScene.lCamera.OnMouseScroll(pEvent.wheel.y);
    }
    #pragma endregion
}
#pragma endregion

#pragma region Main Loop
int main()
{
    SDL_Window* lWindow = nullptr;
    SDL_GLContext context = nullptr;
    lScene.Initialise(&lWindow, &context, windowWidth, windowHeight, "Particle Sim");
    if(!lScene.isSceneInitialized())
    {
        std::cerr << "Scene initialization failed. Exiting..." << std::endl;
        return 1;
    }

    SDL_SetWindowRelativeMouseMode(lWindow, true);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    ImGui_ImplSDL3_InitForOpenGL(lWindow, context);
    ImGui_ImplOpenGL3_Init();

    if(lWindow == nullptr || context == nullptr)
    {
        lScene.Cleanup(lWindow, context);
        return 1;
    }

    lScene.InitCube();
    lScene.InitPlane();
    lScene.InitWater();
    lScene.InitParticle(MAX_PARTICLE_NUMBER); // Initialize 100,000 particles
    bool running = true;
    auto previousFrame = SDL_GetPerformanceCounter();
    int maxParticleCount = MAX_PARTICLE_NUMBER; // Maximum number of particles
    bool lightParametersOpen = false;
    
    #pragma region Main Loop
    while(running)
    {
        SDL_Event event;
        while(SDL_PollEvent(&event))
        {
            bool isMouseEvent = (event.type == SDL_EVENT_MOUSE_MOTION || 
                        event.type == SDL_EVENT_MOUSE_WHEEL || 
                        event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || 
                        event.type == SDL_EVENT_MOUSE_BUTTON_UP);
            if(!isMouseRelative || !isMouseEvent)
            {
                ImGui_ImplSDL3_ProcessEvent(&event);
            }
            HandleEvent(event, running);
        }
        
        #pragma region Keyboard Input Handling
        const auto currentFrame = SDL_GetPerformanceCounter();
        const float deltaTime = static_cast<float>(currentFrame - previousFrame) /
            static_cast<float>(lFrequency);
        previousFrame = currentFrame;
        sceneParameters.deltaTime = std::min(deltaTime, 0.1f); // Update delta time in scene parameters
        for(const auto& [key, pressed] : keys)
        {
            if(pressed)
                lScene.lCamera.OnKeyboardInput(key, deltaTime);
        }
        #pragma endregion

        #pragma region ImGUI
        // (After event loop)
        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const float guiWindowWidth = std::clamp(windowWidth * 0.45f, 480.0f, 640.0f);
        const float sceneWindowHeight = (sceneParameters.isColorManual || lightParametersOpen)
            ? std::clamp(windowHeight * 0.55f, 420.0f, 560.0f)
            : std::clamp(windowHeight * 0.25f, 220.0f, 320.0f);
        const float helpWindowHeight = std::clamp(windowHeight * 0.45f, 320.0f, 480.0f);

        ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_Once);
        ImGui::SetNextWindowSize(ImVec2(guiWindowWidth, sceneWindowHeight));

        ImGui::GetIO().FontGlobalScale = 1.5f;
        ImGui::Begin("Scene Parameters");
        ImGui::Text("Particles number : ");
        ImGui::SliderInt("##0", &sceneParameters.activeParticleCount, 1, maxParticleCount);
        ImGui::Checkbox("Highlight drops bouncing off the cube", &sceneParameters.highlightCubeHits);
        ImGui::Spacing();

        if(ImGui::CollapsingHeader("Particle Color Parameters"))
        {
            ImGui::Checkbox("Manual Color", &sceneParameters.isColorManual);
            if(sceneParameters.isColorManual)
            {
                ImGui::ColorEdit3("##ParticleColor", glm::value_ptr(sceneParameters.particleColor));
                // Particles colors presets
                ImGui::NewLine();
                if(ImGui::Button("Snow Preset"))
                {
                    sceneParameters.particleColor = glm::vec3(0.845f, 0.880f, 0.951f);
                }
                if(ImGui::Button("Default/Rain"))
                {
                    sceneParameters.particleColor = glm::vec3(95/255.0f, 166/255.0f, 238/255.0f);
                }
                ImGui::NewLine();
                
            }

        }
        lightParametersOpen = ImGui::CollapsingHeader("Light Parameters");
        if(lightParametersOpen)
        {
            ImGui::Text("Light Direction:");
            ImGui::SliderFloat3("##LightDir", glm::value_ptr(sceneParameters.lightDirection), -1.0f, 1.0f);
            ImGui::Text("Light Color:");
            ImGui::ColorEdit4("##LightColor", glm::value_ptr(sceneParameters.lightColor));
            ImGui::Text("Light Intensity:");
            ImGui::SliderFloat("##LightIntensity", &sceneParameters.lightIntensity, 0.0f, 10.0f);

            if(ImGui::Button("Reset Light Parameters"))
            {
                sceneParameters.lightDirection = glm::vec3(1.0f, -1.0f, 0.6f);
                sceneParameters.lightColor = glm::vec4(1.0f);
                sceneParameters.lightIntensity = 1.0f;
            }
        }
        ImGui::Spacing();
        ImGui::Text("FPS: %.1f", FPS);
        ImGui::End();

        if(HelpWindowOpened)
        {
            ImGui::SetNextWindowPos(
                ImVec2(std::max(10.0f, static_cast<float>(windowWidth) - guiWindowWidth - 10.0f), 10.0f)
            );
            ImGui::SetNextWindowSize(ImVec2(guiWindowWidth, helpWindowHeight));
            ImGui::Begin("Help Window");
            ImGui::Text("Controls:");
            ImGui::Text("Z/Q/S/D: Move camera");
            ImGui::Text("Mouse: Look around");
            ImGui::Text("Mouse Wheel: Accelerate or decelerate camera speed");
            ImGui::Text("F1: Toggle mouse relative mode");
            ImGui::Text("F10: Toggle manual color mode");
            ImGui::Text("F11: Toggle fullscreen mode");
            ImGui::Text("H: Toggle this help window");
            ImGui::Text("R: Reset camera position");
            ImGui::Text("ESC: Exit application");
            ImGui::End();
        }
        #pragma endregion

        lScene.DrawScene(windowWidth, windowHeight, sceneParameters);
        ImGui::Render();
        
        #pragma region FPS Calculation
        frameCount++;
        FPS = frameCount/deltaTime;
        // std::cout << "FPS: " << FPS << std::endl; // Multiply by 2 because we measure over 1.0 seconds
        frameCount = 0;
        lTimer = currentFrame;
        
        #pragma endregion
        // Rendering
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(lWindow);
    }
    #pragma endregion
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    
    lScene.Cleanup(lWindow, context);


    return 0;
}
#pragma endregion
