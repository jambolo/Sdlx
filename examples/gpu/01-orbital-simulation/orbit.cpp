#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUComputePass.h>
#include <Sdlx/GPUComputePipeline.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPUGraphicsPipelineBuilder.h>
#include <Sdlx/GPURenderPass.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUUploader.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "math.h"
#include "shaders.h"

struct Asteroid {
    Vector3 pos;
    float padding1;
    Vector3 vel;
    float padding2;
};

struct UniformDataCompute {
    float timescale;
    float numAsteroids;
    float deltaTime;
};

struct Vertex {
    float x, y, z;
};

// The shaders are WGSL, which only SDL builds with the WebGPU backend (newer than SDL 3.4) have. With an SDL without it
// the device can't be created, and the example reports that and exits.
#ifdef SDL_GPU_SHADERFORMAT_WGSL
constexpr SDL_GPUShaderFormat SHADER_FORMAT = SDL_GPU_SHADERFORMAT_WGSL;
#else
constexpr SDL_GPUShaderFormat SHADER_FORMAT = 1u << 30; // not a format of any backend
#endif

constexpr float ASTEROID_SIZE = 15000.0f;
constexpr float MAX_ASTEROIDS = 4000000.0f;
constexpr float EARTH_RADIUS = 6371000.0f;
constexpr float RESOLUTION_X = 800.0f;
constexpr float RESOLUTION_Y = 600.0f;

// By pressing left or right arrow on your keyboard you can decrease/increase the time scale (how fast time goes)
constexpr float TIMESCALES[6] = {1.0f, 10.0f, 100.0f, 1000.0f, 2500.0f, 5000.0f};

// Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. Members
// are destroyed in reverse order, so the GPU objects go first, then the device, then the window and the video
// subsystem.
class OrbitApp : public Sdlx::Application {
  public:
    Result init(std::vector<std::string> const &) override;
    Result iterate() override;
    Result event(Sdlx::Event const &event) override;

  private:
    bool initPipelines();
    bool createAsteroids(Sdlx::GPUUploader &uploader);
    bool initBuffers();

    Sdlx::Subsystem video_;

    bool shouldRecreateAsteroids_ = false;
    bool leftClickDown_ = false;

    Uint32 numAsteroids_ = 0;
    Uint32 minDistance_ = 0;
    Uint32 maxDistance_ = 0;
    Uint32 cameraDistance_ = 0; // KM

    float cameraRotation_ = 0;
    float cameraRotationVelocity_ = 0;

    float deltaTime_ = 0;
    float timescale_ = 0;
    int timescaleIndex_ = 0;
    Uint64 timeLastIter_ = 0;

    Sdlx::Window window_;
    Sdlx::GPUDevice device_;
    Sdlx::GPUGraphicsPipeline graphicsPipeline_;
    Sdlx::GPUComputePipeline computePipeline_;

    Sdlx::GPUBuffer vtxBuffer_, idxBuffer_;
    Sdlx::GPUBuffer asteroidBuf_;
};

bool OrbitApp::initPipelines() {
    // The shaders are WGSL. GPUShader::load picks SPIR-V, DXIL or MSL from files or blobs, so these are made from
    // create infos instead.
    SDL_GPUShaderCreateInfo vsInfo{};
    vsInfo.code = reinterpret_cast<Uint8 const *>(vtxShader);
    vsInfo.code_size = SDL_strlen(vtxShader);
    vsInfo.entrypoint = "main";
    vsInfo.format = SHADER_FORMAT;
    vsInfo.num_uniform_buffers = 1;
    vsInfo.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    Sdlx::GPUShader vs(device_, vsInfo);

    SDL_GPUShaderCreateInfo fsInfo{};
    fsInfo.code = reinterpret_cast<Uint8 const *>(frgShader);
    fsInfo.code_size = SDL_strlen(frgShader);
    fsInfo.entrypoint = "main";
    fsInfo.format = SHADER_FORMAT;
    fsInfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    Sdlx::GPUShader fs(device_, fsInfo);

    // We'll enable backface culling here.
    // I'm not nearly good enough of a graphics programmer
    // to explain what backface culling in a simple manner,
    // but TLDR it's pretty much a free performance boost.
    SDL_GPURasterizerState rasterizer{};
    rasterizer.cull_mode = SDL_GPU_CULLMODE_BACK;
    rasterizer.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;

    // The builder keeps the shaders and the description arrays, and fills in the create info's pointers to them.
    // Note: I couldn't be bothered to do depth testing. Sorry!
    graphicsPipeline_ = Sdlx::GPUGraphicsPipelineBuilder()
                            .vertexShader(std::move(vs))
                            .fragmentShader(std::move(fs))
                            .primitiveType(SDL_GPU_PRIMITIVETYPE_TRIANGLELIST)
                            .vertexBuffer(0, sizeof(Vertex))
                            .vertexAttribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0)
                            .rasterizer(rasterizer)
                            .colorTarget(device_.getSwapchainTextureFormat(window_))
                            .build(device_);

    SDL_GPUComputePipelineCreateInfo computeInfo{};
    computeInfo.code = reinterpret_cast<Uint8 const *>(cmpShader);
    computeInfo.code_size = SDL_strlen(cmpShader);
    computeInfo.entrypoint = "main";
    computeInfo.format = SHADER_FORMAT;
    computeInfo.num_readwrite_storage_buffers = 1;
    computeInfo.num_uniform_buffers = 1;
    computeInfo.threadcount_x = 64;
    computeInfo.threadcount_y = 1;
    computeInfo.threadcount_z = 1;
    computePipeline_ = Sdlx::GPUComputePipeline(device_, computeInfo);

    return graphicsPipeline_ && computePipeline_;
}

bool OrbitApp::createAsteroids(Sdlx::GPUUploader &uploader) {
    // We'll create a storage buffer which'll store each asteroid's position and velocity.
    // This will be written to in the compute shader, and then read from in the vertex shader.
    // If we're recreating the asteroids, assigning the new buffer releases the previous asteroid buffer,
    // since otherwise we'd waste a TON of GPU memory and eventually crash.
    SDL_GPUBufferCreateInfo bufferInfo{};
    bufferInfo.size = sizeof(Asteroid) * numAsteroids_;
    bufferInfo.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE |
                       SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
    asteroidBuf_ = Sdlx::GPUBuffer(device_, bufferInfo);
    if (!asteroidBuf_) {
        return false;
    }

    // This loop will create all the asteroids and randomly spread them out in Earth's orbit.
    std::vector<Asteroid> asteroids(numAsteroids_);
    for (Uint32 i = 0; i < numAsteroids_; i++) {
        Uint32 distance = static_cast<Uint32>(SDL_max(SDL_rand(maxDistance_), static_cast<Sint32>(minDistance_)));

        float theta = (2.0f * SDL_PI_F * static_cast<float>(i)) / static_cast<float>(numAsteroids_);
        float finalDist = EARTH_RADIUS + static_cast<float>(distance);

        asteroids[i].pos.x = finalDist * std::sin(theta);
        asteroids[i].pos.z = finalDist * std::cos(theta);

        asteroids[i].vel.x = (7700 * std::cos(theta)) * (1 + SDL_randf() / 5);
        asteroids[i].vel.z = (7700 * -std::sin(theta)) * (1 + SDL_randf() / 5);
        // We give some initial random velocity to the Y axis to spread the asteroids out a little.
        asteroids[i].vel.y = 1500 * SDL_randf();
    }

    // The uploader copies the data into a transfer buffer now, and uploads it to the storage buffer when the caller
    // records or submits it. Its transfer buffers are released with it, since we don't need them any more.
    return uploader.queueBuffer(asteroidBuf_, 0, asteroids.data(), sizeof(Asteroid) * numAsteroids_);
}

bool OrbitApp::initBuffers() {
    // We'll create our vertex & index buffers here.
    // Since we're using instancing, we only need one cube mesh for all asteroids.

    // This is just a cube's raw data.
    const float a = ASTEROID_SIZE;
    const Vertex vertices[24] = {
        {-a, -a, -a}, {a, -a, -a}, {a, a, -a}, {-a, a, -a}, {-a, -a, a}, {a, -a, a}, {a, a, a}, {-a, a, a},
        {-a, -a, -a}, {-a, a, -a}, {-a, a, a}, {-a, -a, a}, {a, -a, -a}, {a, a, -a}, {a, a, a}, {a, -a, a},
        {-a, -a, -a}, {-a, -a, a}, {a, -a, a}, {a, -a, -a}, {-a, a, -a}, {-a, a, a}, {a, a, a}, {a, a, -a},
    };
    const Uint16 indices[] = {0,  1,  2,  0,  2,  3,  6,  5,  4,  7,  6,  4,  8,  9,  10, 8,  10, 11,
                              14, 13, 12, 15, 14, 12, 16, 17, 18, 16, 18, 19, 22, 21, 20, 23, 22, 20};

    // In order to upload anything to the GPU, you must copy it into a transfer buffer and upload it from there in a
    // "copy pass". createWithData does all of that: it creates the buffer and submits the upload.
    vtxBuffer_ = Sdlx::GPUBuffer::createWithData(device_, SDL_GPU_BUFFERUSAGE_VERTEX, vertices, sizeof(vertices));
    idxBuffer_ = Sdlx::GPUBuffer::createWithData(device_, SDL_GPU_BUFFERUSAGE_INDEX, indices, sizeof(indices));
    if (!vtxBuffer_ || !idxBuffer_) {
        return false;
    }

    // While we're here, we'll also upload our initial asteroid data. submit() records the queued uploads in a copy
    // pass of a command buffer of its own and submits it.
    Sdlx::GPUUploader uploader(device_);
    return createAsteroids(uploader) && uploader.submit();
}

// The program is an Application, which also runs under Emscripten.
// You can also run a traditional main loop if you want to, but you'll have to do a bit of screwing around to get it
// working with Emscripten.
OrbitApp::Result OrbitApp::init(std::vector<std::string> const &) {
    video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
    if (!video_) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed (%s)", SDL_GetError());
        return Result::FAILURE;
    }

    window_ = Sdlx::Window("Orbit Simulation", static_cast<int>(RESOLUTION_X), static_cast<int>(RESOLUTION_Y));
    if (!window_) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateWindow failed (%s)", SDL_GetError());
        return Result::FAILURE;
    }

    // We'll create the GPUDevice here. This device will be used to interface with the GPU.
    // This takes in three arguments: The shader format(s) you support, whether or not debug mode is enabled, and an
    // optional driver name.
    //
    // The shader format(s) argument allows you to say "Hey, I can give shaders in these formats!".
    // This lets you support Vulkan, DX12, Metal, and WebGPU while still using the same GPU code.
    //
    // However, in this example we are only supporting WGSL, which is WebGPU's shading language.
    // (Quite frankly, I just didn't wanna rewrite the shader code in HLSL.)
    device_ = Sdlx::GPUDevice(SHADER_FORMAT, true);
    if (!device_) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "This example only supports SDL_GPU through webgpu");
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateGPUDevice failed (%s)", SDL_GetError());
        return Result::FAILURE;
    }

    numAsteroids_ = 100000;
    minDistance_ = 75000;
    maxDistance_ = 78000;
    cameraDistance_ = 10000; // cameraDistance is in kilometers
    timescale_ = TIMESCALES[3];
    timescaleIndex_ = 3;

    // In order to render an image to the window, you must claim the window for the device.
    // This creates the "swapchain", allowing you to later call (waitAnd)acquireSwapchainTexture.
    if (!device_.claimWindow(window_)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_ClaimWindowForGPUDevice failed (%s)", SDL_GetError());
        return Result::FAILURE;
    }

    if (!initPipelines() || !initBuffers()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "GPU setup failed (%s)", SDL_GetError());
        return Result::FAILURE;
    }

    // We have to set this here, since this is part of the delta time calculations and dividing by 0 is not good.
    timeLastIter_ = SDL_GetTicksNS();

    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Press left or right to change timescale.");
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Press up or down to increase/decrease asteroid count.");

    // We'll return Result::CONTINUE, which says that the app initialization succeeded, and that the app should continue
    // running.
    return Result::CONTINUE;
}

// This function runs once per frame, and therefore we'll put our GPU rendering code here.
OrbitApp::Result OrbitApp::iterate() {
    Uint64 timeLastIter = timeLastIter_;

    timeLastIter_ = SDL_GetTicksNS();
    deltaTime_ = static_cast<float>(timeLastIter_ - timeLastIter) / 1e9f;

    // This code changes the camera rotation by cameraRotationVelocity. It then also divides the velocity by 1.15f to
    // apply some drag.
    cameraRotation_ += cameraRotationVelocity_;
    cameraRotationVelocity_ /= 1.15f;

    // We'll acquire a command buffer here.
    // In order to run anything on the GPU, you must first acquire a GPU command buffer.
    // After you've acquired the buffer, you proceed to fill it with GPU commands. (e.g: draw this, upload that, clear
    // this, etc...)
    // Once you've filled the command buffer with all your GPU commands, you "submit" it.
    // This sends the commands to the GPU where they'll be run.
    Sdlx::GPUCommandBuffer cmdBuf = device_.acquireCommandBuffer();
    if (!cmdBuf) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Couldn't acquire a command buffer (%s)", SDL_GetError());
        return Result::FAILURE;
    }

    // If the asteroid count's changed we'll have to upload the new asteroids.
    if (shouldRecreateAsteroids_) {
        // Important note with the WebGPU backend: There's an edge case in WebGPU which makes it so that any swapchain
        // texture you've previously acquired will instantly be destroyed if you map a transfer buffer. I have no idea
        // why it does that, but it does. Keep that in mind!
        // record() uploads the new asteroids in a copy pass of this frame's command buffer.
        Sdlx::GPUUploader uploader(device_);
        if (createAsteroids(uploader)) {
            uploader.record(cmdBuf);
        }

        shouldRecreateAsteroids_ = false;
    }

    // This code starts a "compute pass". A compute pass is a pass in which you execute compute shaders.
    // This is unlike a copy pass, which copies data, and a render pass, which renders triangles.
    //
    // A compute shader is a special kind of shader which allows you to run non-graphics related code on a GPU.
    // This example makes use of compute shaders to simulate each asteroid's orbit direcly on the GPU, without any input
    // from the CPU.
    // This not only simplifies the code, but this also runs much better than if we were to run the simulation on the
    // CPU.
    // Using this compute shader, I can simulate 4 million asteroids in less than a millisecond on my 6700XT, without
    // ever uploading any data from the CPU.
    //
    // (Note that we're binding the asteroid buffer here, since R/W compute storage buffers must be bound when the
    // compute pass begins.)
    SDL_GPUStorageBufferReadWriteBinding asteroidBinding{};
    asteroidBinding.buffer = asteroidBuf_.get();
    asteroidBinding.cycle = false;
    {
        Sdlx::GPUComputePass computePass = cmdBuf.beginComputePass(nullptr, 0, &asteroidBinding, 1);

        // We'll bind our compute pipeline here.
        computePass.bindComputePipeline(computePipeline_);

        // We'll push our uniform data here. This doesn't include all that much, just the deltaTime, amount of
        // asteroids, and the timescale.
        UniformDataCompute uniforms{};
        uniforms.deltaTime = deltaTime_;
        uniforms.numAsteroids = static_cast<float>(numAsteroids_);
        uniforms.timescale = timescale_;
        cmdBuf.pushComputeUniformData(0, &uniforms, sizeof(UniformDataCompute));

        // Finally, we'll dispatch our compute. This tells the GPU "hey, run this compute code please".
        // Since we've previously set our X thread size to 64, we'll have to divide the asteroid count by 64 to get our
        // thread dispatch size.
        computePass.dispatch(numAsteroids_ / 64, 1, 1);

        // Compute is finished, let's move on to the rendering!
        computePass.end();
    }

    // As written about in the asteroid upload code above, WebGPU has a weird edge case where mapping a buffer will
    // destroy any currently acquired swapchain textures.
    // So, the swapchain acquisition is done as late as possible here, to prevent shenanigans.
    Sdlx::GPUTexture swapchainTexture;
    cmdBuf.waitAndAcquireSwapchainTexture(
        window_, swapchainTexture); // We don't care about the texture's size since we already know it

    // If the swapchain texture's empty, we won't bother doing anything.
    // An empty swapchain texture means that we can't render to the swapchain right now, for some reason.
    // This is normal behaviour (for example: if the window's not visible this'll be empty), so we'll just skip over
    // the rendering code if that's the case.
    if (swapchainTexture) {
        // This is some basic matrix math that creates perspective and also allows us to move the camera around.
        Matrix4x4 proj = Matrix4x4_CreatePerspectiveFieldOfView(75.0f * SDL_PI_F / 180.0f, RESOLUTION_X / RESOLUTION_Y,
                                                                0.001f, 200.0f);
        const float dist = static_cast<float>(cameraDistance_) * 1000;
        Matrix4x4 view =
            Matrix4x4_CreateLookAt(Vector3{dist * std::sin(cameraRotation_), dist, dist * std::cos(cameraRotation_)},
                                   Vector3{0, 0, 0}, Vector3{0, 1, 0});
        Matrix4x4 viewproj = Matrix4x4_Multiply(proj, view);

        // In order to start a render pass you have to provide your color targets.
        // In this example there's only one color target (the swapchain), so that's all we care about.
        SDL_GPUColorTargetInfo colorTargetInfo{};
        colorTargetInfo.texture = swapchainTexture.get();
        colorTargetInfo.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
        colorTargetInfo.load_op =
            SDL_GPU_LOADOP_CLEAR; // We'll tell the GPU to clear the color target to pure black here.
        colorTargetInfo.store_op =
            SDL_GPU_STOREOP_STORE; // We'll want to keep the finished image so that we can display it to the user.

        // Finally, we'll begin our render pass.
        Sdlx::GPURenderPass renderPass = cmdBuf.beginRenderPass(&colorTargetInfo, 1, nullptr);

        // We'll first bind our pipeline, vertex & index buffers.
        renderPass.bindGraphicsPipeline(graphicsPipeline_);
        renderPass.bindVertexBuffer(0, vtxBuffer_);
        renderPass.bindIndexBuffer(idxBuffer_, SDL_GPU_INDEXELEMENTSIZE_16BIT);

        // We'll bind our asteroid storage buffer here (which was previously updated by the compute pass) so that the
        // vertex shader can access the asteroid position.
        renderPass.bindVertexStorageBuffer(0, asteroidBuf_);
        // We'll push our combined view + projection matrix to the GPU here.
        cmdBuf.pushVertexUniformData(0, &viewproj, sizeof(Matrix4x4));

        // Time to draw all of the asteroids. I wasn't very fancy with it, so the "asteroids" are in reality just
        // cubes.
        // This example is mostly a showcase of WebGPU's compute abilities.
        // You can see here that we pass in numAsteroids_ here as our instance count.
        // This tells the GPU "hey, you'll be rendering the exact same thing a billion times, no need for multiple draw
        // calls."
        // This greatly speeds up rendering since there's only one draw call for the GPU.
        renderPass.drawIndexedPrimitives(36, numAsteroids_, 0, 0, 0);

        // We're done with our render pass, so we'll end it here.
        renderPass.end();
    }

    // Finally, it's time to submit our command buffer.
    // All of the swapchain stuff is handled for you, so we don't need to bother with presentation and such.
    cmdBuf.submit();

    return Result::CONTINUE;
}

// This function gets run whenever an event occurs (e.g keyboard input)
OrbitApp::Result OrbitApp::event(Sdlx::Event const &event) {
    if (event.type() == SDL_EVENT_QUIT) {
        // If the "quit" event's happened we'll return Result::SUCCESS, which says that we're done with our app.
        return Result::SUCCESS;
    }

    if (event.type() == SDL_EVENT_KEY_DOWN) {
        if (event->key.scancode == SDL_SCANCODE_LEFT) {
            if (timescaleIndex_ > 0) {
                timescaleIndex_ -= 1;
                timescale_ = TIMESCALES[timescaleIndex_];
            }

            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Timescale: %.3f", static_cast<double>(timescale_));
        } else if (event->key.scancode == SDL_SCANCODE_RIGHT) {
            if (timescaleIndex_ < 5) {
                timescaleIndex_ += 1;
                timescale_ = TIMESCALES[timescaleIndex_];
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Timescale: %.3f", static_cast<double>(timescale_));
        } else if (event->key.scancode == SDL_SCANCODE_UP &&
                   static_cast<float>(numAsteroids_ + 100000) <= MAX_ASTEROIDS) {
            numAsteroids_ += 100000;
            shouldRecreateAsteroids_ = true;

            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Asteroid count: %i", static_cast<int>(numAsteroids_));
        } else if (event->key.scancode == SDL_SCANCODE_DOWN && (static_cast<int>(numAsteroids_) - 100000) >= 10000) {
            numAsteroids_ -= 100000;
            shouldRecreateAsteroids_ = true;

            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Asteroid count: %i", static_cast<int>(numAsteroids_));
        }
    }

    if (event.type() == SDL_EVENT_MOUSE_WHEEL) {
        cameraDistance_ -= static_cast<Uint32>(event->wheel.integer_y * 500);
    }

    // If left click is pressed down on the mouse, we'll hide it and allow the user to rotate the camera view.
    if (event.type() == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type() == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (event->button.button == 1) {
            leftClickDown_ = event->button.down;
            window_.setRelativeMouseMode(leftClickDown_);
        }
    }

    if (event.type() == SDL_EVENT_MOUSE_MOTION) {
        if (leftClickDown_) {
            cameraRotationVelocity_ += event->motion.xrel / 2000.0f;
        }
    }

    return Result::CONTINUE;
}

SDLX_APPLICATION_MAIN(OrbitApp)
