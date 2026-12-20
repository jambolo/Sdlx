#include <Sdlx/Renderer.h>
#include <Sdlx/Sprite.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/TextureAtlas.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {
using Sdlx::AnimatedSprite;
using Sdlx::Sprite;
using Sdlx::SpriteAnimation;
using Sdlx::TextureAtlas;
using Frame = SpriteAnimation::Frame;
using Mode = SpriteAnimation::Mode;
using Seconds = std::chrono::duration<double>;

constexpr double INF = std::numeric_limits<double>::infinity();
constexpr double NAN_VALUE = std::numeric_limits<double>::quiet_NaN();

// Atlas texture, 32x8: four 8x8 cells, solid red, green, blue and yellow (regions 0 to 3).
class AnimatedSpriteTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fill(0, 255, 0, 0);
        fill(8, 0, 255, 0);
        fill(16, 0, 0, 255);
        fill(24, 255, 255, 0);
        texture = Sdlx::Texture(renderer, pixels);
        texture.setScaleMode(Sdlx::ScaleMode::NEAREST);
        texture.setBlendMode(Sdlx::BlendMode::BLEND);
        atlas = TextureAtlas(texture);
        for (int i = 0; i < 4; ++i) {
            atlas.addRegion("r" + std::to_string(i), SDL_FRect{static_cast<float>(i * 8), 0.0f, 8.0f, 8.0f});
        }
        clearTarget();
    }

    void fill(int x, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        SDL_Rect const rect{x, 0, 8, 8};
        pixels.fillRect(&rect, pixels.mapRGBA(r, g, b, 255));
    }

    void clearTarget() {
        renderer.setDrawColor(0, 0, 0, 255);
        renderer.clear();
    }

    void expectPixel(int x, int y, int r, int g, int b) const {
        std::uint8_t pr = 0;
        std::uint8_t pg = 0;
        std::uint8_t pb = 0;
        std::uint8_t pa = 0;
        ASSERT_TRUE(target.readPixel(x, y, pr, pg, pb, pa));
        EXPECT_EQ(pr, r) << "red at " << x << "," << y;
        EXPECT_EQ(pg, g) << "green at " << x << "," << y;
        EXPECT_EQ(pb, b) << "blue at " << x << "," << y;
    }

    // Draws at (10,10), flushes and returns the draw result.
    bool drawAndFlush(Sprite &sprite) {
        sprite.setPosition(10.0f, 10.0f);
        bool const result = sprite.draw(renderer);
        EXPECT_TRUE(renderer.flush());
        return result;
    }

    // Frames of regions 0, 1, 2, ... with the given durations.
    std::shared_ptr<SpriteAnimation const> make(std::vector<double> const &durations, Mode mode) {
        std::vector<Frame> frames;
        for (std::size_t i = 0; i < durations.size(); ++i) {
            frames.push_back(Frame{i, Seconds(durations[i])});
        }
        return SpriteAnimation::create(atlas, frames, mode);
    }

    Sdlx::Surface target{32, 32, SDL_PIXELFORMAT_RGBA32};
    Sdlx::Surface pixels{32, 8, SDL_PIXELFORMAT_RGBA32};
    Sdlx::Renderer renderer{target};
    Sdlx::Texture texture;
    TextureAtlas atlas;
};

using SpriteAnimationTest = AnimatedSpriteTest;

std::string errorOf(std::shared_ptr<SpriteAnimation const> const &animation) {
    EXPECT_EQ(animation, nullptr);
    return SDL_GetError();
}

TEST_F(SpriteAnimationTest, CreateFailsWithoutFrames) {
    SDL_ClearError();
    EXPECT_EQ(errorOf(SpriteAnimation::create(atlas, {})), "Animation has no frames");
}

TEST_F(SpriteAnimationTest, CreateFailsForInvalidRegion) {
    SDL_ClearError();
    EXPECT_EQ(
        errorOf(SpriteAnimation::create(atlas, {Frame{0, Seconds(1.0)}, Frame{atlas.getRegionCount(), Seconds(1.0)}})),
        "Invalid atlas region");
}

TEST_F(SpriteAnimationTest, CreateFailsForInvalidDuration) {
    for (double const d : {-0.5, NAN_VALUE, INF, -INF}) {
        SDL_ClearError();
        EXPECT_EQ(errorOf(SpriteAnimation::create(atlas, {Frame{0, Seconds(1.0)}, Frame{1, Seconds(d)}})),
                  "Invalid frame duration");
    }
}

TEST_F(SpriteAnimationTest, Getters) {
    auto const animation = make({0.5, 0.25, 1.0}, Mode::PING_PONG);
    ASSERT_NE(animation, nullptr);
    EXPECT_EQ(animation->getMode(), Mode::PING_PONG);
    EXPECT_EQ(animation->getFrameCount(), 3u);
    ASSERT_EQ(animation->getFrames().size(), 3u);
    EXPECT_EQ(animation->getFrames()[1].region, 1u);
    EXPECT_EQ(animation->getFrames()[1].duration.count(), 0.25);
    EXPECT_EQ(animation->getFrameRegion(2).name, "r2");
    EXPECT_EQ(animation->getFrameRegion(2).rect.x, 16.0f);
    EXPECT_EQ(animation->getTexture().get(), texture.get());
    EXPECT_EQ(animation->getDuration().count(), 1.75);
    EXPECT_EQ(animation->getCycleDuration().count(), 2.0 * 1.75 - 0.5 - 1.0);
    EXPECT_EQ(make({0.5, 0.25}, Mode::LOOP)->getCycleDuration().count(), 0.75);
    EXPECT_EQ(make({0.5, 0.25}, Mode::ONCE)->getCycleDuration().count(), 0.75);
    EXPECT_EQ(make({0.5}, Mode::PING_PONG)->getCycleDuration().count(), 0.5);
}

TEST_F(SpriteAnimationTest, LoopFrameAt) {
    auto const a = make({1.0, 1.0, 1.0}, Mode::LOOP);
    EXPECT_EQ(a->frameAt(Seconds(0.5)), 0u);
    EXPECT_EQ(a->frameAt(Seconds(1.5)), 1u);
    EXPECT_EQ(a->frameAt(Seconds(2.5)), 2u);
    EXPECT_EQ(a->frameAt(Seconds(3.0)), 0u);
    EXPECT_EQ(a->frameAt(Seconds(3.5)), 0u);
    EXPECT_EQ(a->frameAt(Seconds(4.5)), 1u);
    EXPECT_EQ(a->frameAt(Seconds(-1.0)), 0u);
    EXPECT_EQ(a->frameAt(Seconds(NAN_VALUE)), 0u);
}

TEST_F(SpriteAnimationTest, BoundariesShowTheFrameThatStarts) {
    auto const a = make({1.0, 1.0, 1.0}, Mode::LOOP);
    EXPECT_EQ(a->frameAt(Seconds(0.0)), 0u);
    EXPECT_EQ(a->frameAt(Seconds(1.0)), 1u);
    EXPECT_EQ(a->frameAt(Seconds(2.0)), 2u);
    EXPECT_EQ(a->frameAt(Seconds(0.999999)), 0u);
}

TEST_F(SpriteAnimationTest, OnceHoldsLastFrame) {
    auto const a = make({1.0, 1.0, 1.0}, Mode::ONCE);
    EXPECT_EQ(a->frameAt(Seconds(2.5)), 2u);
    EXPECT_EQ(a->frameAt(Seconds(3.0)), 2u);
    EXPECT_EQ(a->frameAt(Seconds(1e9)), 2u);
}

TEST_F(SpriteAnimationTest, PingPongOrderDoesNotDoubleEnds) {
    auto const a = make({1.0, 1.0, 1.0}, Mode::PING_PONG);
    EXPECT_EQ(a->getCycleDuration().count(), 4.0);
    std::vector<std::size_t> const expected{0, 1, 2, 1, 0, 1, 2, 1, 0};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(a->frameAt(Seconds(static_cast<double>(i) + 0.5)), expected[i]) << "step " << i;
    }
    EXPECT_EQ(a->frameAt(Seconds(4.0)), 0u);
}

TEST_F(SpriteAnimationTest, PingPongTwoFramesAndOneFrame) {
    auto const two = make({1.0, 1.0}, Mode::PING_PONG);
    EXPECT_EQ(two->getCycleDuration().count(), two->getDuration().count());
    std::vector<std::size_t> const expected{0, 1, 0, 1};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(two->frameAt(Seconds(static_cast<double>(i) + 0.5)), expected[i]) << "step " << i;
    }
    auto const one = make({1.0}, Mode::PING_PONG);
    EXPECT_EQ(one->frameAt(Seconds(0.5)), 0u);
    EXPECT_EQ(one->frameAt(Seconds(1.0)), 0u);
    EXPECT_EQ(one->frameAt(Seconds(7.5)), 0u);
}

TEST_F(SpriteAnimationTest, ZeroDurationFramesAreSkipped) {
    auto const a = make({1.0, 0.0, 1.0}, Mode::LOOP);
    EXPECT_EQ(a->frameAt(Seconds(0.5)), 0u);
    EXPECT_EQ(a->frameAt(Seconds(1.0)), 2u);
    EXPECT_EQ(a->frameAt(Seconds(1.5)), 2u);
    auto const b = make({0.0, 1.0}, Mode::LOOP);
    EXPECT_EQ(b->frameAt(Seconds(0.0)), 1u);
    EXPECT_EQ(b->frameAt(Seconds(0.5)), 1u);
    auto const c = make({1.0, 0.0, 1.0}, Mode::PING_PONG);
    EXPECT_EQ(c->frameAt(Seconds(0.5)), 0u);
    EXPECT_EQ(c->frameAt(Seconds(1.5)), 2u);
    EXPECT_EQ(c->frameAt(Seconds(2.5)), 0u);
}

TEST_F(SpriteAnimationTest, ZeroLengthAnimation) {
    EXPECT_EQ(make({0.0, 0.0}, Mode::LOOP)->frameAt(Seconds(5.0)), 0u);
    EXPECT_EQ(make({0.0, 0.0}, Mode::PING_PONG)->frameAt(Seconds(5.0)), 0u);
    EXPECT_EQ(make({0.0, 0.0}, Mode::ONCE)->frameAt(Seconds(0.0)), 1u);
}

TEST_F(AnimatedSpriteTest, AdvanceFollowsLoop) {
    AnimatedSprite sprite(make({0.5, 0.5, 0.5}, Mode::LOOP));
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    sprite.advance(Seconds(0.625));
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    EXPECT_EQ(sprite.getTime().count(), 0.625);
    sprite.advance(Seconds(0.5));
    EXPECT_EQ(sprite.getFrameIndex(), 2u);
    sprite.advance(Seconds(0.5));
    EXPECT_EQ(sprite.getTime().count(), 0.125);
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    EXPECT_FALSE(sprite.isFinished());
}

TEST_F(AnimatedSpriteTest, OnceFinishes) {
    AnimatedSprite sprite(make({0.5, 0.5}, Mode::ONCE));
    sprite.advance(Seconds(0.75));
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    EXPECT_FALSE(sprite.isFinished());
    sprite.advance(Seconds(5.0));
    EXPECT_TRUE(sprite.isFinished());
    EXPECT_EQ(sprite.getTime().count(), 1.0);
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    sprite.advance(Seconds(5.0));
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
}

TEST_F(AnimatedSpriteTest, PingPongAdvance) {
    AnimatedSprite sprite(make({0.5, 0.5, 0.5}, Mode::PING_PONG));
    std::vector<std::size_t> const expected{1, 2, 1, 0, 1, 2};
    sprite.advance(Seconds(0.25));
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    for (std::size_t const frame : expected) {
        sprite.advance(Seconds(0.5));
        EXPECT_EQ(sprite.getFrameIndex(), frame) << "time " << sprite.getTime().count();
    }
}

TEST_F(AnimatedSpriteTest, ZeroLengthAnimationDoesNotHang) {
    AnimatedSprite loop(make({0.0, 0.0}, Mode::LOOP));
    loop.advance(Seconds(10.0));
    EXPECT_EQ(loop.getFrameIndex(), 0u);
    EXPECT_FALSE(loop.isFinished());
    AnimatedSprite pingPong(make({0.0, 0.0}, Mode::PING_PONG));
    pingPong.advance(Seconds(10.0));
    EXPECT_EQ(pingPong.getFrameIndex(), 0u);
    AnimatedSprite once(make({0.0, 0.0}, Mode::ONCE));
    once.advance(Seconds(10.0));
    EXPECT_EQ(once.getFrameIndex(), 1u);
    EXPECT_TRUE(once.isFinished());
}

TEST_F(AnimatedSpriteTest, HugeStepIsConstantTime) {
    AnimatedSprite sprite(make({0.25, 0.25, 0.25, 0.25}, Mode::LOOP));
    sprite.advance(Seconds(1e6 + 0.375));
    EXPECT_EQ(sprite.getTime().count(), std::fmod(1e6 + 0.375, 1.0));
    EXPECT_EQ(sprite.getTime().count(), 0.375);
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
}

static_assert(std::is_same_v<decltype(Frame::duration), std::chrono::duration<double>>,
              "A frame's duration is a std::chrono duration in fractional seconds");
static_assert(!std::is_convertible_v<double, decltype(Frame::duration)>, "A bare number is not a duration");

TEST_F(AnimatedSpriteTest, TakesAnyChronoDuration) {
    using namespace std::chrono_literals;
    AnimatedSprite sprite(SpriteAnimation::create(atlas, {Frame{0, 500ms}, Frame{1, 500ms}}));
    ASSERT_NE(sprite.getAnimation(), nullptr) << SDL_GetError();
    EXPECT_EQ(sprite.getAnimation()->getDuration(), 1s);
    EXPECT_EQ(sprite.getAnimation()->getCycleDuration(), 1000ms);
    EXPECT_EQ(sprite.getAnimation()->frameAt(750ms), 1u);
    sprite.advance(625ms);
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    EXPECT_EQ(sprite.getTime(), 625ms);
    EXPECT_TRUE(sprite.seekTime(std::chrono::microseconds(250000)));
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    EXPECT_EQ(sprite.getTime(), 250ms);
    std::chrono::steady_clock::time_point const start{};
    sprite.advance((start + 500ms) - start); // a difference of clock times
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    EXPECT_EQ(sprite.getTime(), 750ms);
}

TEST_F(AnimatedSpriteTest, InvalidStepsAndSeeksAreIgnored) {
    AnimatedSprite sprite(make({0.5, 0.5, 0.5}, Mode::LOOP));
    sprite.advance(Seconds(0.75));
    for (double const v : {-1.0, NAN_VALUE, INF, -INF}) {
        sprite.advance(Seconds(v));
        EXPECT_FALSE(sprite.seekTime(Seconds(v)));
        EXPECT_EQ(sprite.getTime().count(), 0.75);
        EXPECT_EQ(sprite.getFrameIndex(), 1u);
    }
}

TEST_F(AnimatedSpriteTest, PlayPauseRestart) {
    AnimatedSprite sprite(make({0.5, 0.5}, Mode::ONCE));
    EXPECT_TRUE(sprite.isPlaying());
    sprite.pause();
    EXPECT_FALSE(sprite.isPlaying());
    sprite.advance(Seconds(0.75));
    EXPECT_EQ(sprite.getTime().count(), 0.0);
    sprite.play();
    sprite.advance(Seconds(0.75));
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    sprite.advance(Seconds(1.0));
    ASSERT_TRUE(sprite.isFinished());
    sprite.play();
    EXPECT_TRUE(sprite.isFinished());
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    sprite.pause();
    sprite.restart();
    EXPECT_TRUE(sprite.isPlaying());
    EXPECT_FALSE(sprite.isFinished());
    EXPECT_EQ(sprite.getTime().count(), 0.0);
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
}

TEST_F(AnimatedSpriteTest, SeekTimeAndSeekFrame) {
    AnimatedSprite sprite(make({0.5, 0.25, 0.5}, Mode::LOOP));
    EXPECT_TRUE(sprite.seekTime(Seconds(0.625)));
    EXPECT_EQ(sprite.getTime().count(), 0.625);
    EXPECT_EQ(sprite.getFrameIndex(), 1u);
    EXPECT_TRUE(sprite.seekTime(Seconds(1.5)));
    EXPECT_EQ(sprite.getTime().count(), 0.25);
    EXPECT_TRUE(sprite.seekFrame(2));
    EXPECT_EQ(sprite.getTime().count(), 0.75);
    EXPECT_EQ(sprite.getFrameIndex(), 2u);
    EXPECT_FALSE(sprite.seekFrame(3));
    EXPECT_EQ(sprite.getFrameIndex(), 2u);
    EXPECT_EQ(sprite.getTime().count(), 0.75);

    AnimatedSprite once(make({0.5, 0.5}, Mode::ONCE));
    EXPECT_TRUE(once.seekTime(Seconds(9.0)));
    EXPECT_EQ(once.getTime().count(), 1.0);
    EXPECT_TRUE(once.isFinished());

    AnimatedSprite none;
    EXPECT_FALSE(none.seekTime(Seconds(0.5)));
    EXPECT_FALSE(none.seekFrame(0));
}

TEST_F(AnimatedSpriteTest, DrawsCurrentFrame) {
    AnimatedSprite sprite(make({0.5, 0.5, 0.5}, Mode::LOOP));
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(14, 14, 255, 0, 0);
    clearTarget();
    sprite.advance(Seconds(0.625));
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(14, 14, 0, 255, 0);
    clearTarget();
    sprite.advance(Seconds(0.5));
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(14, 14, 0, 0, 255);
}

TEST_F(AnimatedSpriteTest, FrameRegionOriginIsApplied) {
    TextureAtlas withOrigins(texture);
    withOrigins.addRegion("a", SDL_FRect{0.0f, 0.0f, 8.0f, 8.0f}, SDL_FPoint{4.0f, 4.0f});
    withOrigins.addRegion("b", SDL_FRect{8.0f, 0.0f, 8.0f, 8.0f}, SDL_FPoint{0.0f, 0.0f});
    AnimatedSprite sprite(SpriteAnimation::create(withOrigins, {Frame{0, Seconds(0.5)}, Frame{1, Seconds(0.5)}}));
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(6, 6, 255, 0, 0);
    expectPixel(13, 13, 255, 0, 0);
    expectPixel(5, 5, 0, 0, 0);
    expectPixel(14, 14, 0, 0, 0);
    clearTarget();
    sprite.advance(Seconds(0.75));
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(10, 10, 0, 255, 0);
    expectPixel(17, 17, 0, 255, 0);
    expectPixel(9, 9, 0, 0, 0);
    expectPixel(6, 6, 0, 0, 0);
}

TEST_F(AnimatedSpriteTest, DefaultSpriteIsEmpty) {
    AnimatedSprite sprite;
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(renderer));
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'texture' is invalid");
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    EXPECT_FALSE(sprite.isFinished());
    EXPECT_EQ(sprite.getAnimation(), nullptr);
    sprite.advance(Seconds(1.0));
    EXPECT_EQ(sprite.getTime().count(), 0.0);
}

TEST_F(AnimatedSpriteTest, SetAnimationNullptrClears) {
    AnimatedSprite sprite(make({0.5, 0.5}, Mode::LOOP));
    sprite.setPosition(3.0f, 4.0f);
    sprite.advance(Seconds(0.75));
    sprite.setAnimation(nullptr);
    EXPECT_EQ(sprite.getAnimation(), nullptr);
    EXPECT_EQ(sprite.getTime().count(), 0.0);
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    EXPECT_EQ(sprite.getTexture().get(), nullptr);
    EXPECT_EQ(sprite.getPosition().x, 3.0f);
    EXPECT_FALSE(sprite.draw(renderer));
}

TEST_F(AnimatedSpriteTest, SetAnimationResetsTimeAndPlaying) {
    AnimatedSprite sprite(make({0.5, 0.5}, Mode::LOOP));
    sprite.advance(Seconds(0.75));
    sprite.pause();
    sprite.setAnimation(make({0.5, 0.5, 0.5}, Mode::LOOP));
    EXPECT_EQ(sprite.getTime().count(), 0.0);
    EXPECT_EQ(sprite.getFrameIndex(), 0u);
    EXPECT_TRUE(sprite.isPlaying());
}

TEST_F(AnimatedSpriteTest, DrawThroughSpriteReference) {
    AnimatedSprite animated(make({0.5, 0.5}, Mode::LOOP));
    animated.advance(Seconds(0.75));
    Sprite &sprite = animated;
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(14, 14, 0, 255, 0);
}

TEST_F(AnimatedSpriteTest, CopiesShareTheAnimation) {
    auto const animation = make({0.5, 0.5}, Mode::LOOP);
    long const before = animation.use_count();
    AnimatedSprite a(animation);
    EXPECT_EQ(animation.use_count(), before + 1);
    AnimatedSprite b = a;
    EXPECT_EQ(animation.use_count(), before + 2);
    EXPECT_EQ(a.getAnimation(), b.getAnimation());
    b.advance(Seconds(0.75));
    EXPECT_EQ(a.getFrameIndex(), 0u);
    EXPECT_EQ(b.getFrameIndex(), 1u);
}

class SpriteLifetimeAnimated : public AnimatedSpriteTest {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(SpriteLifetimeAnimated, AnimationOutlivesAtlasAndTexture) {
    std::shared_ptr<SpriteAnimation const> animation;
    {
        Sdlx::Texture local(renderer, pixels);
        local.setScaleMode(Sdlx::ScaleMode::NEAREST);
        TextureAtlas localAtlas(local);
        localAtlas.addRegion("a", SDL_FRect{0.0f, 0.0f, 8.0f, 8.0f});
        localAtlas.addRegion("b", SDL_FRect{8.0f, 0.0f, 8.0f, 8.0f});
        animation = SpriteAnimation::create(localAtlas, {Frame{0, Seconds(0.5)}, Frame{1, Seconds(0.5)}});
    }
    ASSERT_NE(animation, nullptr);
    EXPECT_EQ(animation->getFrameRegion(1).name, "b");
    AnimatedSprite sprite(animation);
    sprite.advance(Seconds(0.75));
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(14, 14, 0, 255, 0);
}

TEST_F(SpriteLifetimeAnimated, SpriteKeepsAnimationAlive) {
    std::weak_ptr<SpriteAnimation const> watch;
    {
        AnimatedSprite sprite;
        {
            auto animation = make({0.5, 0.5}, Mode::LOOP);
            watch = animation;
            sprite.setAnimation(animation);
        }
        EXPECT_FALSE(watch.expired());
        AnimatedSprite copy = sprite;
        sprite = AnimatedSprite();
        EXPECT_FALSE(watch.expired());
    }
    EXPECT_TRUE(watch.expired());
}

TEST_F(SpriteLifetimeAnimated, DrawFailsAfterRendererReset) {
    {
        AnimatedSprite sprite(make({0.5, 0.5}, Mode::LOOP));
        renderer.reset();
        EXPECT_FALSE(sprite.draw(renderer));
    }
    atlas = TextureAtlas();
}

TEST_F(SpriteLifetimeAnimated, DrawFailsAfterQuit) {
    auto animation = make({0.5, 0.5}, Mode::LOOP);
    AnimatedSprite sprite(animation);
    SDL_Quit();
    EXPECT_FALSE(sprite.draw(renderer));
    sprite = AnimatedSprite();
    animation.reset();
    atlas = TextureAtlas();
}

} // namespace
