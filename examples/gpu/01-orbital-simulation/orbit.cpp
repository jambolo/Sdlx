#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUComputePass.h>
#include <Sdlx/GPUComputePipeline.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPURenderPass.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <cmath>
#include <cstring>
#include <memory>

#include "math.h"
#include "shaders.h"

struct Asteroid
{
    Vector3 pos;
    float padding1;
    Vector3 vel;
    float padding2;
};

struct UniformDataCompute
{
    float timescale;
    float numAsteroids;
    float deltaTime;
};

struct Vertex
{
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

// The wrappers release their GPU objects when the struct is deleted. Members are destroyed in reverse order, so the
// GPU objects go first, then the device, then the window and SDL itself.
struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};

    bool shouldRecreateAsteroids = false;
    bool leftClickDown = false;

    Uint32 numAsteroids = 0;
    Uint32 minDistance = 0;
    Uint32 maxDistance = 0;
    Uint32 cameraDistance = 0; // KM

    float cameraRotation = 0;
    float cameraRotationVelocity = 0;

    float deltaTime = 0;
    float timescale = 0;
    int timescaleIndex = 0;
    Uint64 timeLastIter = 0;

    Sdlx::Window window;
    Sdlx::GPUDevice device;
    Sdlx::GPUShader vs, fs;
    Sdlx::GPUGraphicsPipeline graphicsPipeline;
    Sdlx::GPUComputePipeline computePipeline;

    Sdlx::GPUBuffer vtxBuffer, idxBuffer;
    Sdlx::GPUBuffer asteroidBuf;

    bool initPipelines();
    bool createAsteroids(Sdlx::GPUCopyPass &copyPass);
    bool initBuffers();
};

bool AppState::initPipelines()
{
    SDL_GPUShaderCreateInfo vsInfo{};
    vsInfo.code = reinterpret_cast<Uint8 const *>(vtxShader);
    vsInfo.code_size = SDL_strlen(vtxShader);
    vsInfo.entrypoint = "main";
    vsInfo.format = SHADER_FORMAT;
    vsInfo.num_uniform_buffers = 1;
    vsInfo.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs = Sdlx::GPUShader(device, vsInfo);

    SDL_GPUShaderCreateInfo fsInfo{};
    fsInfo.code = reinterpret_cast<Uint8 const *>(frgShader);
    fsInfo.code_size = SDL_strlen(frgShader);
    fsInfo.entrypoint = "main";
    fsInfo.format = SHADER_FORMAT;
    fsInfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fs = Sdlx::GPUShader(device, fsInfo);

    // Note: I couldn't be bothered to do depth testing. Sorry!
    SDL_GPUColorTargetDescription colorTarget{};
    colorTarget.format = device.getSwapchainTextureFormat(window);

    SDL_GPUVertexBufferDescription vertexBuffer{};
    vertexBuffer.slot = 0;
    vertexBuffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    vertexBuffer.instance_step_rate = 0;
    vertexBuffer.pitch = sizeof(Vertex);

    SDL_GPUVertexAttribute vertexAttribute{};
    vertexAttribute.buffer_slot = 0;
    vertexAttribute.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    vertexAttribute.location = 0;
    vertexAttribute.offset = 0;

    SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.target_info.num_color_targets = 1;
    pipelineInfo.target_info.color_target_descriptions = &colorTarget;
    pipelineInfo.vertex_input_state.num_vertex_buffers = 1;
    pipelineInfo.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
    pipelineInfo.vertex_input_state.num_vertex_attributes = 1;
    pipelineInfo.vertex_input_state.vertex_attributes = &vertexAttribute;
    // We'll enable backface culling here.
    // I'm not nearly good enough of a graphics programmer
    // to explain what backface culling in a simple manner,
    // but TLDR it's pretty much a free performance boost.
    pipelineInfo.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
    pipelineInfo.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pipelineInfo.vertex_shader = vs.get();
    pipelineInfo.fragment_shader = fs.get();
    graphicsPipeline = Sdlx::GPUGraphicsPipeline(device, pipelineInfo);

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
    computePipeline = Sdlx::GPUComputePipeline(device, computeInfo);

    return vs && fs && graphicsPipeline && computePipeline;
}

bool AppState::createAsteroids(Sdlx::GPUCopyPass &copyPass)
{
    // We'll create a storage buffer which'll store each asteroid's position and velocity.
    // This will be written to in the compute shader, and then read from in the vertex shader.
    // If we're recreating the asteroids, assigning the new buffer releases the previous asteroid buffer,
    // since otherwise we'd waste a TON of GPU memory and eventually crash.
    SDL_GPUBufferCreateInfo bufferInfo{};
    bufferInfo.size = sizeof(Asteroid) * numAsteroids;
    bufferInfo.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE |
                       SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
    asteroidBuf = Sdlx::GPUBuffer(device, bufferInfo);

    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.size = sizeof(Asteroid) * numAsteroids;
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    Sdlx::GPUTransferBuffer asteroidTransferBuffer(device, transferInfo);
    if (!asteroidBuf || !asteroidTransferBuffer) {
        return false;
    }

    {
        // The Map unmaps the transfer buffer when it goes out of scope.
        auto map = asteroidTransferBuffer.map(false);
        if (!map) {
            return false;
        }
        Asteroid *asteroidData = static_cast<Asteroid *>(map.data());

        // This loop will create all the asteroids and randomly spread them out in Earth's orbit.
        for (Uint32 i = 0; i < numAsteroids; i++) {
            Uint32 distance = static_cast<Uint32>(SDL_max(SDL_rand(maxDistance), static_cast<Sint32>(minDistance)));

            float theta = (2.0f * SDL_PI_F * static_cast<float>(i)) / static_cast<float>(numAsteroids);
            float finalDist = EARTH_RADIUS + static_cast<float>(distance);

            asteroidData[i].pos.x = finalDist * std::sin(theta);
            asteroidData[i].pos.z = finalDist * std::cos(theta);

            asteroidData[i].vel.x = (7700 * std::cos(theta)) * (1 + SDL_randf() / 5);
            asteroidData[i].vel.z = (7700 * -std::sin(theta)) * (1 + SDL_randf() / 5);
            // We give some initial random velocity to the Y axis to spread the asteroids out a little.
            asteroidData[i].vel.y = 1500 * SDL_randf();
        }
    }

    // We'll upload the transfer buffer's data to the storage buffer with this upload call. The transfer buffer is
    // released at the end of this function, since we don't need it any more.
    return copyPass.uploadToBuffer(asteroidTransferBuffer, 0, asteroidBuf, 0, sizeof(Asteroid) * numAsteroids, false);
}

bool AppState::initBuffers()
{
    // We'll create our vertex & index buffers here.
    // Since we're using instancing, we only need one cube mesh for all asteroids.
    SDL_GPUBufferCreateInfo vtxInfo{};
    vtxInfo.size = sizeof(Vertex) * 24;
    vtxInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vtxBuffer = Sdlx::GPUBuffer(device, vtxInfo);

    SDL_GPUBufferCreateInfo idxInfo{};
    idxInfo.size = sizeof(Uint16) * 36;
    idxInfo.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    idxBuffer = Sdlx::GPUBuffer(device, idxInfo);

    // We'll have to create a transfer buffer to upload our mesh data.
    // We'll be smart here and use the same buffer for both uploads, so we'll make it large enough to fit both the
    // vertex & index data.
    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.size = (sizeof(Uint16) * 36) + (sizeof(Vertex) * 24);
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    Sdlx::GPUTransferBuffer meshTransferBuffer(device, transferInfo);
    if (!vtxBuffer || !idxBuffer || !meshTransferBuffer) {
        return false;
    }

    {
        // We'll map the transfer buffer so we can upload our cube mesh to the GPU. The Map unmaps it at the end of
        // the scope, so we can upload to the vertex & index buffers from it.
        auto map = meshTransferBuffer.map(false);
        if (!map) {
            return false;
        }
        Vertex *transferData = static_cast<Vertex *>(map.data());
        Uint16 *indexData = reinterpret_cast<Uint16 *>(&transferData[24]);

        // This is just a cube's raw data.
        const float a = ASTEROID_SIZE;
        const Vertex vertices[24] = {
            {-a, -a, -a}, {a, -a, -a}, {a, a, -a}, {-a, a, -a}, {-a, -a, a}, {a, -a, a},
            {a, a, a},    {-a, a, a},  {-a, -a, -a}, {-a, a, -a}, {-a, a, a},  {-a, -a, a},
            {a, -a, -a},  {a, a, -a},  {a, a, a},   {a, -a, a},  {-a, -a, -a}, {-a, -a, a},
            {a, -a, a},   {a, -a, -a}, {-a, a, -a}, {-a, a, a},  {a, a, a},    {a, a, -a},
        };
        std::memcpy(transferData, vertices, sizeof(vertices));
        const Uint16 indices[] = {0,  1,  2,  0,  2,  3,  6,  5,  4,  7,  6,  4,  8,  9,  10, 8,  10, 11,
                                  14, 13, 12, 15, 14, 12, 16, 17, 18, 16, 18, 19, 22, 21, 20, 23, 22, 20};
        std::memcpy(indexData, indices, sizeof(indices));
    }

    // We'll acquire a command buffer and begin a copy pass.
    // In order to upload anything to the GPU in SDLGPU, you must first begin a "copy pass".
    // Within this copy pass, you can... copy data. Once you're finished with the copy pass,
    // you end it and then continue on with whatever else you need to do.
    Sdlx::GPUCommandBuffer cmdBuf = device.acquireCommandBuffer();
    if (!cmdBuf) {
        return false;
    }
    Sdlx::GPUCopyPass copyPass = cmdBuf.beginCopyPass();

    // While we're here, we'll also upload our initial asteroid data.
    bool ok = createAsteroids(copyPass);

    ok = copyPass.uploadToBuffer(meshTransferBuffer, 0, vtxBuffer, 0, sizeof(Vertex) * 24, false) && ok;
    // Remember that we're using the same transfer buffer here, so we'll add the vertex data size to the offset.
    ok = copyPass.uploadToBuffer(meshTransferBuffer, sizeof(Vertex) * 24, idxBuffer, 0, sizeof(Uint16) * 36, false) &&
         ok;

    copyPass.end();
    return cmdBuf.submit() && ok;
}

// We're using the SDL callbacks here, since they generally play nicer with Emscripten.
// You can also run a traditional main loop if you want to, but you'll have to do a bit of screwing around to get it
// working with Emscripten.
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed (%s)", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    state->window = Sdlx::Window("Orbit Simulation", static_cast<int>(RESOLUTION_X), static_cast<int>(RESOLUTION_Y));
    if (!state->window) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateWindow failed (%s)", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    // We'll create the GPUDevice here. This device will be used to interface with the GPU.
    // This takes in three arguments: The shader format(s) you support, whether or not debug mode is enabled, and an
    // optional driver name.
    //
    // The shader format(s) argument allows you to say "Hey, I can give shaders in these formats!".
    // This lets you support Vulkan, DX12, Metal, and WebGPU while still using the same SDLGPU code.
    //
    // However, in this example we are only supporting WGSL, which is WebGPU's shading language.
    // (Quite frankly, I just didn't wanna rewrite the shader code in HLSL.)
    state->device = Sdlx::GPUDevice(SHADER_FORMAT, true);
    if (!state->device) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "This example only supports SDL_GPU through webgpu");
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateGPUDevice failed (%s)", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    state->numAsteroids = 100000;
    state->minDistance = 75000;
    state->maxDistance = 78000;
    state->cameraDistance = 10000; // cameraDistance is in kilometers
    state->timescale = TIMESCALES[3];
    state->timescaleIndex = 3;

    // In order to render an image to the window with SDLGPU, you must claim the window for the device.
    // This creates the "swapchain", allowing you to later call (waitAnd)acquireSwapchainTexture.
    if (!state->device.claimWindow(state->window)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_ClaimWindowForGPUDevice failed (%s)", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!state->initPipelines() || !state->initBuffers()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "GPU setup failed (%s)", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    // We have to set this here, since this is part of the delta time calculations and dividing by 0 is not good.
    state->timeLastIter = SDL_GetTicksNS();

    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Press left or right to change timescale.");
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Press up or down to increase/decrease asteroid count.");

    *appstate = state.release();
    // We'll return SDL_APP_CONTINUE, which tells SDL that the app initialization succeeded, and that the app should
    // continue running.
    return SDL_APP_CONTINUE;
}

// This function runs once per frame, and therefore we'll put our GPU rendering code here.
SDL_AppResult SDL_AppIterate(void *appstate)
{
    AppState &app = *static_cast<AppState *>(appstate);
    Uint64 timeLastIter = app.timeLastIter;

    app.timeLastIter = SDL_GetTicksNS();
    app.deltaTime = static_cast<float>(app.timeLastIter - timeLastIter) / 1e9f;

    // This code changes the camera rotation by cameraRotationVelocity. It then also divides the velocity by 1.15f to
    // apply some drag.
    app.cameraRotation += app.cameraRotationVelocity;
    app.cameraRotationVelocity /= 1.15f;

    // We'll acquire a command buffer here.
    // In order to run anything on the GPU, you must first acquire a GPU command buffer.
    // After you've acquired the buffer, you proceed to fill it with GPU commands. (e.g: draw this, upload that, clear
    // this, etc...)
    // Once you've filled the command buffer with all your GPU commands, you "submit" it.
    // This sends the commands to the GPU where they'll be run.
    Sdlx::GPUCommandBuffer cmdBuf = app.device.acquireCommandBuffer();
    if (!cmdBuf) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Couldn't acquire a command buffer (%s)", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    // If the asteroid count's changed we'll have to upload the new asteroids.
    if (app.shouldRecreateAsteroids) {
        // Important note with the WebGPU backend: There's an edge case in WebGPU which makes it so that any swapchain
        // texture you've previously acquired will instantly be destroyed if you map a transfer buffer. I have no idea
        // why it does that, but it does. Keep that in mind!
        Sdlx::GPUCopyPass copyPass = cmdBuf.beginCopyPass();

        app.createAsteroids(copyPass);
        copyPass.end();

        app.shouldRecreateAsteroids = false;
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
    // (Note that we're binding the asteroid buffer here, since SDLGPU requires R/W compute storage buffers to be bound
    // when the compute pass begins.)
    SDL_GPUStorageBufferReadWriteBinding asteroidBinding{};
    asteroidBinding.buffer = app.asteroidBuf.get();
    asteroidBinding.cycle = false;
    {
        Sdlx::GPUComputePass computePass = cmdBuf.beginComputePass(nullptr, 0, &asteroidBinding, 1);

        // We'll bind our compute pipeline here.
        computePass.bindComputePipeline(app.computePipeline);

        // We'll push our uniform data here. This doesn't include all that much, just the deltaTime, amount of
        // asteroids, and the timescale.
        UniformDataCompute uniforms{};
        uniforms.deltaTime = app.deltaTime;
        uniforms.numAsteroids = static_cast<float>(app.numAsteroids);
        uniforms.timescale = app.timescale;
        cmdBuf.pushComputeUniformData(0, &uniforms, sizeof(UniformDataCompute));

        // Finally, we'll dispatch our compute. This tells the GPU "hey, run this compute code please".
        // Since we've previously set our X thread size to 64, we'll have to divide the asteroid count by 64 to get our
        // thread dispatch size.
        computePass.dispatch(app.numAsteroids / 64, 1, 1);

        // Compute is finished, let's move on to the rendering!
        computePass.end();
    }

    // As written about in the asteroid upload code above, WebGPU has a weird edge case where mapping a buffer will
    // destroy any currently acquired swapchain textures.
    // So, the swapchain acquisition is done as late as possible here, to prevent shenanigans.
    Sdlx::GPUTexture swapchainTexture;
    cmdBuf.waitAndAcquireSwapchainTexture(app.window, swapchainTexture); // We don't care about the texture's size since we already know it

    // If the swapchain texture's empty, we won't bother doing anything.
    // An empty swapchain texture means that we can't render to the swapchain right now, for some reason.
    // This is normal behaviour (for example: if the window's not visible this'll be empty), so we'll just skip over
    // the rendering code if that's the case.
    if (swapchainTexture) {
        // This is some basic matrix math that creates perspective and also allows us to move the camera around.
        Matrix4x4 proj = Matrix4x4_CreatePerspectiveFieldOfView(75.0f * SDL_PI_F / 180.0f, RESOLUTION_X / RESOLUTION_Y,
                                                                0.001f, 200.0f);
        const float dist = static_cast<float>(app.cameraDistance) * 1000;
        Matrix4x4 view = Matrix4x4_CreateLookAt(
            Vector3{dist * std::sin(app.cameraRotation), dist, dist * std::cos(app.cameraRotation)},
            Vector3{0, 0, 0}, Vector3{0, 1, 0});
        Matrix4x4 viewproj = Matrix4x4_Multiply(proj, view);

        // In order to start a render pass in SDLGPU you have to provide your color targets.
        // In this example there's only one color target (the swapchain), so that's all we care about.
        SDL_GPUColorTargetInfo colorTargetInfo{};
        colorTargetInfo.texture = swapchainTexture.get();
        colorTargetInfo.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
        colorTargetInfo.load_op = SDL_GPU_LOADOP_CLEAR;   // We'll tell the GPU to clear the color target to pure black here.
        colorTargetInfo.store_op = SDL_GPU_STOREOP_STORE; // We'll want to keep the finished image so that we can display it to the user.

        // Finally, we'll begin our render pass.
        Sdlx::GPURenderPass renderPass = cmdBuf.beginRenderPass(&colorTargetInfo, 1, nullptr);

        // We'll first bind our pipeline, vertex & index buffers.
        renderPass.bindGraphicsPipeline(app.graphicsPipeline);
        renderPass.bindVertexBuffer(0, app.vtxBuffer);
        renderPass.bindIndexBuffer(app.idxBuffer, SDL_GPU_INDEXELEMENTSIZE_16BIT);

        // We'll bind our asteroid storage buffer here (which was previously updated by the compute pass) so that the
        // vertex shader can access the asteroid position.
        renderPass.bindVertexStorageBuffer(0, app.asteroidBuf);
        // We'll push our combined view + projection matrix to the GPU here.
        cmdBuf.pushVertexUniformData(0, &viewproj, sizeof(Matrix4x4));

        // Time to draw all of the asteroids. I wasn't very fancy with it, so the "asteroids" are in reality just
        // cubes.
        // This example is mostly a showcase of WebGPU's compute abilities.
        // You can see here that we pass in app.numAsteroids here as our instance count.
        // This tells the GPU "hey, you'll be rendering the exact same thing a billion times, no need for multiple draw
        // calls."
        // This greatly speeds up rendering since there's only one draw call for the GPU.
        renderPass.drawIndexedPrimitives(36, app.numAsteroids, 0, 0, 0);

        // We're done with our render pass, so we'll end it here.
        renderPass.end();
    }

    // Finally, it's time to submit our command buffer.
    // SDLGPU handles all of the swapchain stuff for you, so we don't need to bother with presentation and such.
    cmdBuf.submit();

    return SDL_APP_CONTINUE;
}

// This callback gets run whenever an event occurs (e.g keyboard input)
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    AppState &app = *static_cast<AppState *>(appstate);

    if (event->type == SDL_EVENT_QUIT) {
        // If the "quit" event's happened we'll return SDL_APP_SUCCESS, which tells SDL that we're done with our app.
        return SDL_APP_SUCCESS;
    }

    if (event->type == SDL_EVENT_KEY_DOWN) {
        if (event->key.scancode == SDL_SCANCODE_LEFT) {
            if (app.timescaleIndex > 0) {
                app.timescaleIndex -= 1;
                app.timescale = TIMESCALES[app.timescaleIndex];
            }

            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Timescale: %.3f", static_cast<double>(app.timescale));
        } else if (event->key.scancode == SDL_SCANCODE_RIGHT) {
            if (app.timescaleIndex < 5) {
                app.timescaleIndex += 1;
                app.timescale = TIMESCALES[app.timescaleIndex];
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Timescale: %.3f", static_cast<double>(app.timescale));
        } else if (event->key.scancode == SDL_SCANCODE_UP &&
                   static_cast<float>(app.numAsteroids + 100000) <= MAX_ASTEROIDS) {
            app.numAsteroids += 100000;
            app.shouldRecreateAsteroids = true;

            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Asteroid count: %i", static_cast<int>(app.numAsteroids));
        } else if (event->key.scancode == SDL_SCANCODE_DOWN && (static_cast<int>(app.numAsteroids) - 100000) >= 10000) {
            app.numAsteroids -= 100000;
            app.shouldRecreateAsteroids = true;

            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "Asteroid count: %i", static_cast<int>(app.numAsteroids));
        }
    }

    if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        app.cameraDistance -= static_cast<Uint32>(event->wheel.integer_y * 500);
    }

    // If left click is pressed down on the mouse, we'll hide it and allow the user to rotate the camera view.
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (event->button.button == 1) {
            app.leftClickDown = event->button.down;
            app.window.setRelativeMouseMode(app.leftClickDown);
        }
    }

    if (event->type == SDL_EVENT_MOUSE_MOTION) {
        if (app.leftClickDown) {
            app.cameraRotationVelocity += event->motion.xrel / 2000.0f;
        }
    }

    return SDL_APP_CONTINUE;
}

// This callback is called when the app is shutting down.
// The wrappers free our GPU resources, release the window from the device, and destroy the device and window.
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
