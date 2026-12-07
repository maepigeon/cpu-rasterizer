#include <SDL3/SDL.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "tiny_gltf.h"

#include <iostream>
#include <inttypes.h>

#include <rasterizer/CPURender/RasterizerGeometry.hpp>
#include <rasterizer/CPURender/RenderManager.hpp>
#include <rasterizer/IOEngine/InputGeometryQueries.hpp>
#include <rasterizer/IOEngine/Camera.hpp>
#include <rasterizer/GLTFManager.hpp>
#include <rasterizer/ModelsManager.hpp>
#include <rasterizer/Model.hpp>
#include <rasterizer/ModelLoader.hpp>
#include <time.h>


std::unordered_map<std::string, std::string> parseArgs(int argc, char* argv[]) {
    std::unordered_map<std::string, std::string> args;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        size_t colon = arg.find(':');
        if (colon != std::string::npos) {
            std::string key = arg.substr(0, colon);
            std::string value = arg.substr(colon + 1);
            args[key] = value;
        }
    }
    return args;
}

void displayHelp() {
    std::cout << "Execution failed..." << std::endl << std::endl;
    std::cout << "Usage: cpu-rasterizer width/w:width[Int] height/h:height[Int] model:model[String] Scale:scale[double]" << std::endl;
}

int main(int argc, char* argv[]) {
    
    std::unordered_map<std::string, std::string> args = parseArgs(argc, argv);
    int width  = args.count("width") ? std::stoi(args["width"]) : args.count("w") ? std::stoi(args["w"]) : 400;
    int height = args.count("height") ? std::stoi(args["height"]) : args.count("h") ? std::stoi(args["h"]) : 300;
    std::string modelGLTFPath = args.count("model") ? args["model"] : "../demo-scene/assets/Tetrahedron-uv.gltf";
    double scale = args.count("scale") ? std::stod(args["scale"]) : args.count("s") ? std::stod(args["s"]): 1.0;
    if (argc > 1) {
        std::string arg1 = argv[1];
        if (arg1 == "help") {
            displayHelp();
            return -1;
        }
    }
    int windowWidth  = (int)std::round(width  * scale);
    int windowHeight = (int)std::round(height * scale);
    SDL_SetHint(SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK, "1");

    SDL_Init(SDL_INIT_VIDEO);
    int64_t windowFlags = SDL_WINDOW_INPUT_FOCUS;
    SDL_Window* window = SDL_CreateWindow("Renderer", windowWidth, windowHeight, windowFlags);
    
    if (window == nullptr) {
        std::cerr << "SDL_CreateWindow Error: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }
    std::cout << "Ready\n";

    rasterizer::ModelsManager modelsManager;
    rasterizer::ModelIndex modelIdx = modelsManager.loadModelToSceneFromGLTF(modelGLTFPath);
    modelsManager.getModel(modelIdx).worldTransform = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -5.0f));

    rasterizer::Color blackBackground = {0, 0, 0, 255};
    SDL_Renderer* sdlRenderer = SDL_CreateRenderer(window, nullptr);
    rasterizer::RenderManager renderer(sdlRenderer, window, blackBackground, width, height);
    rasterizer::InputGeometryQueries queries(renderer.getRasterizer(), (float)scale);
    rasterizer::Camera camera;
    camera.setYawPitch(0.,0.);

    

    // If scale > 1, create a texture to render into at low res, then upscale
    SDL_Texture* scaledTarget = nullptr;
    if (scale > 1) {
        scaledTarget = SDL_CreateTexture(
            sdlRenderer,
            SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_TARGET,
            width, height
            );
        if (!scaledTarget) {
            std::cerr << "SDL_CreateTexture Error: " << SDL_GetError() << std::endl;
        }
        // Nearest-neighbour (pixels stay crisp when scaled up)
        SDL_SetTextureScaleMode(scaledTarget, SDL_SCALEMODE_NEAREST);
    }

    double aspect = width / (float)height;

    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_QUIT - 1);
    SDL_FlushEvents(SDL_EVENT_QUIT + 1, SDL_EVENT_LAST); // delete early input (prevents OS from thinking window is frozen and getting stuck)

    // Main loop
    SDL_Event e;
    bool quit = false;
    uint32_t lastTime = SDL_GetTicks();
    while (!quit) {
        uint32_t currentTime = SDL_GetTicks();
        float deltaTime = (currentTime - lastTime) / 1000.0f; // Convert ms to seconds
        lastTime = currentTime;
        
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_EVENT_QUIT:
                    quit = true;
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    std::cout << "click" << std::endl;
                    if (e.button.button == SDL_BUTTON_RIGHT) { // right click
                        rasterizer::PickResult r = queries.pickAtWindowPos(e.button.x, e.button.y);
                        if (r.hit) {
                            std::cout << "Hit triangle " << r.triangleIndex << std::endl;
                        }
                    }
            }
            camera.processSDLInputEvent(&e);
        }
        renderer.setShadeMode(rasterizer::RGB);
        if (modelsManager.getModel(modelIdx).nTextures() > 0) {
             renderer.setShadeMode(rasterizer::TEXTURE);
        }

        camera.update(deltaTime);
        if (scaledTarget) {
            // Render into the small texture
            SDL_SetRenderTarget(sdlRenderer, scaledTarget);
            renderer.renderModel(modelIdx, modelsManager, &camera, aspect);

            // copy and scale the texture to window
            SDL_SetRenderTarget(sdlRenderer, nullptr);
            SDL_FRect dst = { 0, 0, (float)windowWidth, (float)windowHeight };
            SDL_RenderTexture(sdlRenderer, scaledTarget, nullptr, &dst);
            SDL_RenderPresent(sdlRenderer);
        } else {
            renderer.renderModel(modelIdx, modelsManager, &camera, aspect);
        }
    }
    if (scaledTarget) {
        SDL_DestroyTexture(scaledTarget);
    }
    
    renderer.destroy();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}    
