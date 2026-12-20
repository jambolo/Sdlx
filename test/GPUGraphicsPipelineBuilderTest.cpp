// Tests for GPUGraphicsPipelineBuilder, the fluent builder of graphics pipelines. The tests without a device check the
// description the builder produces; the tests with a device (headless, no window) build pipelines from the shared
// test shaders in GPUTestShaders.h and draw with one.

#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPUGraphicsPipelineBuilder.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstdint>
#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::GPUGraphicsPipeline;
using Sdlx::GPUGraphicsPipelineBuilder;
using Sdlx::GPUShader;
using Sdlx::GPUTexture;
using Sdlx::GPUTransferBuffer;

static_assert(!std::is_copy_constructible_v<GPUGraphicsPipelineBuilder>, "The builder must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUGraphicsPipelineBuilder>, "The builder must be nothrow movable");

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

constexpr SDL_GPUTextureFormat TARGET_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr std::uint32_t SIZE = 8;

} // namespace

// These need no device.

TEST(GPUGraphicsPipelineBuilderTest, DefaultDescription) {
    GPUGraphicsPipelineBuilder b;
    SDL_GPUGraphicsPipelineCreateInfo const info = b.getInfo();
    EXPECT_EQ(info.primitive_type, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST);
    EXPECT_EQ(info.vertex_shader, nullptr);
    EXPECT_EQ(info.fragment_shader, nullptr);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions, nullptr);
    EXPECT_EQ(info.vertex_input_state.num_vertex_buffers, 0u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes, nullptr);
    EXPECT_EQ(info.vertex_input_state.num_vertex_attributes, 0u);
    EXPECT_EQ(info.target_info.color_target_descriptions, nullptr);
    EXPECT_EQ(info.target_info.num_color_targets, 0u);
    EXPECT_FALSE(info.target_info.has_depth_stencil_target);
    EXPECT_EQ(info.multisample_state.sample_count, SDL_GPU_SAMPLECOUNT_1);
    EXPECT_EQ(info.props, 0u);
    EXPECT_FALSE(b.getVertexShader());
    EXPECT_FALSE(b.getFragmentShader());
}

TEST(GPUGraphicsPipelineBuilderTest, SettersAppearInTheDescription) {
    SDL_GPURasterizerState rasterizer{};
    rasterizer.cull_mode = SDL_GPU_CULLMODE_BACK;
    rasterizer.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
    SDL_GPUMultisampleState multisample{};
    multisample.sample_count = SDL_GPU_SAMPLECOUNT_4;
    SDL_GPUDepthStencilState depthStencil{};
    depthStencil.enable_depth_test = true;
    depthStencil.compare_op = SDL_GPU_COMPAREOP_LESS;
    SDL_GPUColorTargetBlendState blend{};
    blend.enable_blend = true;
    blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    SDL_GPUVertexBufferDescription description{};
    description.slot = 3;
    description.pitch = 32;
    description.input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
    description.instance_step_rate = 2;
    SDL_GPUVertexAttribute attribute{};
    attribute.location = 5;
    attribute.buffer_slot = 3;
    attribute.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attribute.offset = 8;

    GPUGraphicsPipelineBuilder b;
    b.primitiveType(Sdlx::GPUGraphicsPipelineBuilder::PrimitiveType::LINE_LIST)
        .vertexBuffer(description)
        .vertexBuffer(1, 16)
        .vertexAttribute(attribute)
        .vertexAttribute(0, 1, Sdlx::GPUGraphicsPipelineBuilder::VertexElementFormat::FLOAT3, 4)
        .rasterizer(rasterizer)
        .multisample(multisample)
        .depthStencil(depthStencil)
        .colorTarget(static_cast<Sdlx::GPUTextureFormat>(TARGET_FORMAT), blend)
        .depthStencilFormat(Sdlx::GPUTextureFormat::D16_UNORM);

    SDL_GPUGraphicsPipelineCreateInfo const info = b.getInfo();
    EXPECT_EQ(info.primitive_type, SDL_GPU_PRIMITIVETYPE_LINELIST);
    ASSERT_EQ(info.vertex_input_state.num_vertex_buffers, 2u);
    ASSERT_NE(info.vertex_input_state.vertex_buffer_descriptions, nullptr);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].slot, 3u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].pitch, 32u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].input_rate, SDL_GPU_VERTEXINPUTRATE_INSTANCE);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].instance_step_rate, 2u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[1].slot, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[1].pitch, 16u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[1].input_rate, SDL_GPU_VERTEXINPUTRATE_VERTEX);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[1].instance_step_rate, 0u);
    ASSERT_EQ(info.vertex_input_state.num_vertex_attributes, 2u);
    ASSERT_NE(info.vertex_input_state.vertex_attributes, nullptr);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].location, 5u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].buffer_slot, 3u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].format, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].offset, 8u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[1].location, 0u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[1].buffer_slot, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[1].format, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[1].offset, 4u);
    EXPECT_EQ(info.rasterizer_state.cull_mode, SDL_GPU_CULLMODE_BACK);
    EXPECT_EQ(info.rasterizer_state.front_face, SDL_GPU_FRONTFACE_CLOCKWISE);
    EXPECT_EQ(info.multisample_state.sample_count, SDL_GPU_SAMPLECOUNT_4);
    EXPECT_TRUE(info.depth_stencil_state.enable_depth_test);
    EXPECT_EQ(info.depth_stencil_state.compare_op, SDL_GPU_COMPAREOP_LESS);
    ASSERT_EQ(info.target_info.num_color_targets, 1u);
    ASSERT_NE(info.target_info.color_target_descriptions, nullptr);
    EXPECT_EQ(info.target_info.color_target_descriptions[0].format, TARGET_FORMAT);
    EXPECT_TRUE(info.target_info.color_target_descriptions[0].blend_state.enable_blend);
    EXPECT_EQ(info.target_info.color_target_descriptions[0].blend_state.src_color_blendfactor,
              SDL_GPU_BLENDFACTOR_SRC_ALPHA);
    EXPECT_EQ(info.target_info.depth_stencil_format, SDL_GPU_TEXTUREFORMAT_D16_UNORM);
    EXPECT_TRUE(info.target_info.has_depth_stencil_target);
}

TEST(GPUGraphicsPipelineBuilderTest, OwnsItsArrays) {
    GPUGraphicsPipelineBuilder b;
    {
        SDL_GPUVertexBufferDescription description{};
        description.slot = 2;
        description.pitch = 24;
        SDL_GPUVertexAttribute attribute{};
        attribute.location = 7;
        attribute.offset = 12;
        SDL_GPUColorTargetBlendState blend{};
        blend.enable_blend = true;
        b.vertexBuffer(description)
            .vertexAttribute(attribute)
            .colorTarget(static_cast<Sdlx::GPUTextureFormat>(TARGET_FORMAT), blend);
    }
    SDL_GPUGraphicsPipelineCreateInfo const info = b.getInfo();
    ASSERT_EQ(info.vertex_input_state.num_vertex_buffers, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].slot, 2u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].pitch, 24u);
    ASSERT_EQ(info.vertex_input_state.num_vertex_attributes, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].location, 7u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].offset, 12u);
    ASSERT_EQ(info.target_info.num_color_targets, 1u);
    EXPECT_EQ(info.target_info.color_target_descriptions[0].format, TARGET_FORMAT);
    EXPECT_TRUE(info.target_info.color_target_descriptions[0].blend_state.enable_blend);
}

TEST(GPUGraphicsPipelineBuilderTest, MovingKeepsTheArrays) {
    GPUGraphicsPipelineBuilder a;
    a.vertexBuffer(4, 20)
        .vertexAttribute(1, 4, Sdlx::GPUGraphicsPipelineBuilder::VertexElementFormat::FLOAT4, 0)
        .colorTarget(static_cast<Sdlx::GPUTextureFormat>(TARGET_FORMAT));

    GPUGraphicsPipelineBuilder b(std::move(a));
    SDL_GPUGraphicsPipelineCreateInfo info = b.getInfo();
    ASSERT_EQ(info.vertex_input_state.num_vertex_buffers, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].slot, 4u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].pitch, 20u);
    ASSERT_EQ(info.vertex_input_state.num_vertex_attributes, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].location, 1u);
    ASSERT_EQ(info.target_info.num_color_targets, 1u);
    EXPECT_EQ(info.target_info.color_target_descriptions[0].format, TARGET_FORMAT);

    GPUGraphicsPipelineBuilder c;
    c = std::move(b);
    info = c.getInfo();
    ASSERT_EQ(info.vertex_input_state.num_vertex_buffers, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_buffer_descriptions[0].pitch, 20u);
    ASSERT_EQ(info.vertex_input_state.num_vertex_attributes, 1u);
    EXPECT_EQ(info.vertex_input_state.vertex_attributes[0].buffer_slot, 4u);
    ASSERT_EQ(info.target_info.num_color_targets, 1u);
    EXPECT_EQ(info.target_info.color_target_descriptions[0].format, TARGET_FORMAT);
}

TEST(GPUGraphicsPipelineBuilderTest, BuildingWithoutADeviceFails) {
    GPUDevice none;
    GPUGraphicsPipelineBuilder b;
    SDL_ClearError();
    GPUGraphicsPipeline p = b.build(none);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

namespace {

// Creates a device for each test, or skips the test if no driver works on this machine or the device accepts none of
// the test shaders' formats
class GPUGraphicsPipelineBuilderWithDeviceTest : public ::testing::Test {
  protected:
    // A GPU device needs the video subsystem, even without a window. The dummy driver keeps it headless.
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        videoInitialized_ = true;
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_) {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        Sdlx::GPUDevice::ShaderFormat const accepted = Sdlx::GPUDevice::ShaderFormat::DXIL |
                                                       Sdlx::GPUDevice::ShaderFormat::MSL |
                                                       Sdlx::GPUDevice::ShaderFormat::DXBC;
        if (!Sdlx::hasAny(device_.getShaderFormats(), accepted)) {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
        }
    }

    // Everything the device created is released before it, and the device before the video subsystem quits
    void TearDown() override {
        builder_ = GPUGraphicsPipelineBuilder();
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    GPUShader vertexShader(GPUDevice const &device) const {
        return GPUShader::load(device, GPUTestShaders::fullscreenBlobs(), Sdlx::GPUShader::Stage::VERTEX);
    }

    GPUShader fragmentShader(GPUDevice const &device) const {
        return GPUShader::load(device, GPUTestShaders::redBlobs(), Sdlx::GPUShader::Stage::FRAGMENT);
    }

    // Gives the builder both shaders of the device and one color target
    void prepare() {
        builder_.vertexShader(vertexShader(device_))
            .fragmentShader(fragmentShader(device_))
            .colorTarget(static_cast<Sdlx::GPUTextureFormat>(TARGET_FORMAT));
        ASSERT_TRUE(builder_.getVertexShader()) << SDL_GetError();
        ASSERT_TRUE(builder_.getFragmentShader()) << SDL_GetError();
    }

    GPUDevice device_;
    GPUGraphicsPipelineBuilder builder_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUGraphicsPipelineBuilderWithDeviceTest, BuildWithoutShadersFails) {
    SDL_ClearError();
    GPUGraphicsPipeline p = builder_.build(device_);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "The pipeline has no vertex shader");

    builder_.vertexShader(vertexShader(device_));
    ASSERT_TRUE(builder_.getVertexShader()) << SDL_GetError();
    SDL_ClearError();
    p = builder_.build(device_);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "The pipeline has no fragment shader");
}

TEST_F(GPUGraphicsPipelineBuilderWithDeviceTest, BuildsAPipeline) {
    prepare();
    builder_.vertexBuffer(0, 16).vertexAttribute(0, 0, Sdlx::GPUGraphicsPipelineBuilder::VertexElementFormat::FLOAT4,
                                                 0);
    GPUGraphicsPipeline p = builder_.build(device_);
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 1u);
    EXPECT_EQ(p.getInfo().vertex_input_state.num_vertex_buffers,
              builder_.getInfo().vertex_input_state.num_vertex_buffers);
    EXPECT_EQ(p.getInfo().vertex_input_state.num_vertex_attributes,
              builder_.getInfo().vertex_input_state.num_vertex_attributes);
}

TEST_F(GPUGraphicsPipelineBuilderWithDeviceTest, BuiltPipelineDraws) {
    prepare();
    GPUGraphicsPipeline pipeline = builder_.build(device_);
    ASSERT_TRUE(pipeline) << SDL_GetError();

    SDL_GPUTextureCreateInfo targetInfo{};
    targetInfo.type = SDL_GPU_TEXTURETYPE_2D;
    targetInfo.format = TARGET_FORMAT;
    targetInfo.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    targetInfo.width = SIZE;
    targetInfo.height = SIZE;
    targetInfo.layer_count_or_depth = 1;
    targetInfo.num_levels = 1;
    GPUTexture target = device_.createTexture(targetInfo);
    GPUTransferBuffer download = device_.createTransferBuffer(
        SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, SIZE * SIZE * 4, 0});
    ASSERT_TRUE(target) << SDL_GetError();
    ASSERT_TRUE(download) << SDL_GetError();

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();

    // Clear the target to black, then draw the full-screen red triangle
    SDL_GPUColorTargetInfo colorTarget{};
    colorTarget.texture = target.get();
    colorTarget.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
    colorTarget.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *renderPass = SDL_BeginGPURenderPass(commands.get(), &colorTarget, 1, nullptr);
    ASSERT_NE(renderPass, nullptr) << SDL_GetError();
    SDL_BindGPUGraphicsPipeline(renderPass, pipeline.get());
    SDL_DrawGPUPrimitives(renderPass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(renderPass);

    SDL_GPUCopyPass *copyPass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUTextureRegion region{};
    region.texture = target.get();
    region.w = SIZE;
    region.h = SIZE;
    region.d = 1;
    SDL_GPUTextureTransferInfo destination{download.get(), 0, SIZE, SIZE};
    SDL_DownloadFromGPUTexture(copyPass, &region, &destination);
    SDL_EndGPUCopyPass(copyPass);

    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    auto map = download.map(false);
    ASSERT_TRUE(map) << SDL_GetError();
    std::uint8_t const *pixels = static_cast<std::uint8_t const *>(map.data());
    for (std::uint32_t i = 0; i < SIZE * SIZE; ++i) {
        EXPECT_EQ(pixels[i * 4 + 0], 255) << "pixel " << i;
        EXPECT_EQ(pixels[i * 4 + 1], 0) << "pixel " << i;
        EXPECT_EQ(pixels[i * 4 + 2], 0) << "pixel " << i;
        EXPECT_EQ(pixels[i * 4 + 3], 255) << "pixel " << i;
    }
}

TEST_F(GPUGraphicsPipelineBuilderWithDeviceTest, ShaderOfAnotherDeviceFails) {
    GPUDevice other(ALL_FORMATS, false);
    if (!other) {
        GTEST_SKIP() << "A second GPU device could not be created: " << SDL_GetError();
    }
    GPUGraphicsPipelineBuilder foreignVertex;
    foreignVertex.vertexShader(vertexShader(other))
        .fragmentShader(fragmentShader(device_))
        .colorTarget(static_cast<Sdlx::GPUTextureFormat>(TARGET_FORMAT));
    ASSERT_TRUE(foreignVertex.getVertexShader()) << SDL_GetError();
    ASSERT_TRUE(foreignVertex.getFragmentShader()) << SDL_GetError();
    SDL_ClearError();
    GPUGraphicsPipeline p = foreignVertex.build(device_);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "The vertex shader belongs to another GPU device");

    GPUGraphicsPipelineBuilder foreignFragment;
    foreignFragment.vertexShader(vertexShader(device_))
        .fragmentShader(fragmentShader(other))
        .colorTarget(static_cast<Sdlx::GPUTextureFormat>(TARGET_FORMAT));
    ASSERT_TRUE(foreignFragment.getVertexShader()) << SDL_GetError();
    ASSERT_TRUE(foreignFragment.getFragmentShader()) << SDL_GetError();
    SDL_ClearError();
    p = foreignFragment.build(device_);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "The fragment shader belongs to another GPU device");

    // The builders hold shaders of the second device, so they go first
    foreignVertex = GPUGraphicsPipelineBuilder();
    foreignFragment = GPUGraphicsPipelineBuilder();
    other.reset();
}

TEST_F(GPUGraphicsPipelineBuilderWithDeviceTest, BuildingTwiceMakesTwoPipelines) {
    prepare();
    GPUGraphicsPipeline a = builder_.build(device_);
    GPUGraphicsPipeline b = builder_.build(device_);
    ASSERT_TRUE(a) << SDL_GetError();
    ASSERT_TRUE(b) << SDL_GetError();
    EXPECT_NE(a.get(), b.get());
    EXPECT_TRUE(builder_.getVertexShader());
    EXPECT_TRUE(builder_.getFragmentShader());
}

TEST_F(GPUGraphicsPipelineBuilderWithDeviceTest, MovingKeepsTheShaders) {
    prepare();
    SDL_GPUShader *const vertex = builder_.getVertexShader().get();
    SDL_GPUShader *const fragment = builder_.getFragmentShader().get();
    ASSERT_NE(vertex, nullptr);
    ASSERT_NE(fragment, nullptr);

    GPUGraphicsPipelineBuilder moved(std::move(builder_));
    EXPECT_EQ(moved.getVertexShader().get(), vertex);
    EXPECT_EQ(moved.getFragmentShader().get(), fragment);
    EXPECT_FALSE(builder_.getVertexShader()); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(builder_.getFragmentShader());
    GPUGraphicsPipeline p = moved.build(device_);
    EXPECT_TRUE(p) << SDL_GetError();
}
