// Tests for Sdlx::Sprite (data/animation behavior) and Sdlx::AnimatedSprite.

#include <Sdlx/Sprite.h>
#include <Sdlx/Surface.h>

#include <gtest/gtest.h>

#include <memory>
#include <type_traits>
#include <utility>

using Sdlx::AnimatedSprite;
using Animation = AnimatedSprite::Animation;
using AnimationGroup = AnimatedSprite::AnimationGroup;

static_assert(!std::is_constructible_v<Sdlx::Sprite, SDL_Surface *>);
static_assert(std::is_constructible_v<Sdlx::Sprite, Sdlx::Surface const &, SDL_Rect const &>);
static_assert(!std::is_constructible_v<AnimatedSprite, Sdlx::Surface const &, AnimationGroup const *>);
static_assert(std::is_constructible_v<AnimatedSprite, Sdlx::Surface const &, std::shared_ptr<AnimationGroup>>);
static_assert(std::is_copy_constructible_v<AnimatedSprite>);
static_assert(std::is_same_v<decltype(std::declval<Sdlx::Sprite const &>().draw(std::declval<Sdlx::Surface &>())), bool>);

namespace
{

// Three images on a sheet, each 10x10, with distinct offsets so the current
// image can be identified. Animations (all three frames last one second each):
//   0: loop, 1: once, 2: ping-pong
class AnimatedSpriteTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        for (int i = 0; i < 3; ++i)
        {
            group->images.push_back({SDL_Rect{i * 10, 0, 10, 10}, i, i * 2});
        }

        Animation animation;
        animation.frames = {{0, 1.0f}, {1, 1.0f}, {2, 1.0f}};

        animation.mode = Animation::MODE_LOOP;
        group->animations.push_back(animation);
        animation.mode = Animation::MODE_ONCE;
        group->animations.push_back(animation);
        animation.mode = Animation::MODE_PINGPONG;
        group->animations.push_back(animation);
    }

    static constexpr int LOOP = 0;
    static constexpr int ONCE = 1;
    static constexpr int PINGPONG = 2;

    std::shared_ptr<AnimationGroup> group = std::make_shared<AnimationGroup>();
};

} // anonymous namespace

TEST(SpriteTest, DefaultConstructorZeroInitializes)
{
    Sdlx::Sprite sprite;

    EXPECT_EQ(sprite.x_, 0.0f);
    EXPECT_EQ(sprite.y_, 0.0f);
    EXPECT_EQ(sprite.rect_.x, 0);
    EXPECT_EQ(sprite.rect_.y, 0);
    EXPECT_EQ(sprite.rect_.w, 0);
    EXPECT_EQ(sprite.rect_.h, 0);
    EXPECT_EQ(sprite.offsetX_, 0);
    EXPECT_EQ(sprite.offsetY_, 0);
}

TEST(SpriteTest, ConstructorStoresArguments)
{
    Sdlx::Sprite sprite(Sdlx::Surface{}, SDL_Rect{1, 2, 3, 4}, 5, 6, 7.5f, 8.5f);

    EXPECT_EQ(sprite.rect_.x, 1);
    EXPECT_EQ(sprite.rect_.y, 2);
    EXPECT_EQ(sprite.rect_.w, 3);
    EXPECT_EQ(sprite.rect_.h, 4);
    EXPECT_EQ(sprite.offsetX_, 5);
    EXPECT_EQ(sprite.offsetY_, 6);
    EXPECT_EQ(sprite.x_, 7.5f);
    EXPECT_EQ(sprite.y_, 8.5f);
}

TEST_F(AnimatedSpriteTest, ConstructorSetsPosition)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group, 3.0f, 4.0f);

    EXPECT_EQ(sprite.x_, 3.0f);
    EXPECT_EQ(sprite.y_, 4.0f);
    EXPECT_EQ(sprite.getAnimation(), 0);
    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.getTime(), 0.0f);
}

TEST_F(AnimatedSpriteTest, ConstructorSelectsFirstFrameOfFirstAnimation)
{
    // Make the first frame something other than image 0, whose values are mostly zero
    group->animations[0].frames[0].index = 2;

    AnimatedSprite sprite(Sdlx::Surface{}, group);

    EXPECT_EQ(sprite.rect_.x, 20);
    EXPECT_EQ(sprite.rect_.w, 10);
    EXPECT_EQ(sprite.rect_.h, 10);
    EXPECT_EQ(sprite.offsetX_, 2);
    EXPECT_EQ(sprite.offsetY_, 4);
}

TEST(AnimatedSpriteEmptyGroupTest, SpriteHasNoImageAndAnimationFunctionsDoNothing)
{
    auto empty = std::make_shared<AnimationGroup>();
    AnimatedSprite sprite(Sdlx::Surface{}, empty);

    sprite.advanceTime(1.0f);
    sprite.service(1.0f);
    sprite.setTime(2.0f);
    sprite.setFrame(1);

    EXPECT_EQ(sprite.getAnimation(), 0);
    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.getTime(), 0.0f);
    EXPECT_EQ(sprite.rect_.w, 0);
    EXPECT_EQ(sprite.rect_.h, 0);
}

TEST_F(AnimatedSpriteTest, AnimationWithNoFramesHasNoImage)
{
    for (int mode : {Animation::MODE_ONCE, Animation::MODE_LOOP, Animation::MODE_PINGPONG})
    {
        Animation none;
        none.mode = Animation::Mode(mode);
        group->animations.push_back(none);
        int const index = int(group->animations.size()) - 1;

        AnimatedSprite sprite(Sdlx::Surface{}, group);
        sprite.playAnimation(index, AnimatedSprite::DIR_BACKWARD);
        EXPECT_EQ(sprite.getAnimation(), index);
        EXPECT_EQ(sprite.getFrame(), 0);
        EXPECT_EQ(sprite.rect_.w, 0);

        sprite.advanceTime(1.5f); // must not read a frame
        EXPECT_EQ(sprite.getFrame(), 0);
        EXPECT_FLOAT_EQ(sprite.getTime(), 1.5f);

        sprite.setTime(2.5f);
        EXPECT_EQ(sprite.getFrame(), 0);
        EXPECT_FLOAT_EQ(sprite.getTime(), 2.5f);
        EXPECT_EQ(sprite.rect_.w, 0);
    }
}

TEST_F(AnimatedSpriteTest, AdvanceTimeCopesWithAFrameListThatBecameShorter)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(2.5f);
    ASSERT_EQ(sprite.getFrame(), 2);

    // The group is shared, so its owner can change it under the sprite
    group->animations[LOOP].frames = {{0, 1.0f}, {1, 1.0f}};

    // Frame 2 no longer exists. The sprite continues from the start of the last
    // frame instead of reading past the end of the list.
    sprite.advanceTime(0.5f);
    EXPECT_EQ(sprite.getFrame(), 1);
    EXPECT_EQ(sprite.rect_.x, 10);

    sprite.advanceTime(0.5f);
    EXPECT_EQ(sprite.getFrame(), 0);
}

TEST(AnimationGroupTest, MembersHaveDefaultValues)
{
    Animation animation;
    EXPECT_EQ(animation.mode, Animation::MODE_ONCE);
    EXPECT_TRUE(animation.frames.empty());

    AnimatedSprite::Frame frame;
    EXPECT_EQ(frame.index, 0);
    EXPECT_EQ(frame.time, 0.0f);

    AnimationGroup::Image image;
    EXPECT_EQ(image.rect.x, 0);
    EXPECT_EQ(image.rect.y, 0);
    EXPECT_EQ(image.rect.w, 0);
    EXPECT_EQ(image.rect.h, 0);
    EXPECT_EQ(image.offsetX, 0);
    EXPECT_EQ(image.offsetY, 0);
}

TEST_F(AnimatedSpriteTest, PlayAnimationForwardStartsAtFirstFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);

    EXPECT_EQ(sprite.getAnimation(), LOOP);
    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.getTime(), 0.0f);
    EXPECT_EQ(sprite.rect_.x, 0);
    EXPECT_EQ(sprite.offsetX_, 0);
    EXPECT_EQ(sprite.offsetY_, 0);
}

TEST_F(AnimatedSpriteTest, PlayAnimationBackwardStartsAtLastFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP, AnimatedSprite::DIR_BACKWARD);

    EXPECT_EQ(sprite.getFrame(), 2);
    EXPECT_EQ(sprite.rect_.x, 20);
    EXPECT_EQ(sprite.offsetX_, 2);
    EXPECT_EQ(sprite.offsetY_, 4);
}

TEST_F(AnimatedSpriteTest, AdvanceWithinFrameDoesNotChangeFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(0.5f);

    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_FLOAT_EQ(sprite.getTime(), 0.5f);
}

TEST_F(AnimatedSpriteTest, AdvanceZeroDoesNothing)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(0.0f);

    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.getTime(), 0.0f);
}

TEST_F(AnimatedSpriteTest, AdvanceCrossesFramesAndUpdatesImage)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(1.5f);

    EXPECT_EQ(sprite.getFrame(), 1);
    EXPECT_EQ(sprite.rect_.x, 10);
    EXPECT_EQ(sprite.offsetX_, 1);
    EXPECT_EQ(sprite.offsetY_, 2);
    EXPECT_FLOAT_EQ(sprite.getTime(), 1.5f);
}

TEST_F(AnimatedSpriteTest, AdvanceExactlyToFrameBoundary)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 1);

    // The time spent in the new frame must be zero, so half a second more stays
    // in the same frame.
    sprite.advanceTime(0.5f);
    EXPECT_EQ(sprite.getFrame(), 1);
    sprite.advanceTime(0.5f);
    EXPECT_EQ(sprite.getFrame(), 2);
}

TEST_F(AnimatedSpriteTest, PartialAdvancesAccumulate)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);

    sprite.advanceTime(0.75f);
    EXPECT_EQ(sprite.getFrame(), 0);
    sprite.advanceTime(0.75f);
    EXPECT_EQ(sprite.getFrame(), 1);
    EXPECT_FLOAT_EQ(sprite.getTime(), 1.5f);
}

TEST_F(AnimatedSpriteTest, LoopWrapsToFirstFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(3.5f);

    EXPECT_EQ(sprite.getFrame(), 0);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 1);
}

TEST_F(AnimatedSpriteTest, BackwardLoopWrapsToLastFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP, AnimatedSprite::DIR_BACKWARD);

    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 1);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 0);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 2);
}

TEST_F(AnimatedSpriteTest, OnceFreezesOnLastFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(ONCE);

    sprite.advanceTime(2.5f);
    EXPECT_EQ(sprite.getFrame(), 2);

    sprite.advanceTime(100.0f);
    EXPECT_EQ(sprite.getFrame(), 2);
    EXPECT_EQ(sprite.rect_.x, 20);
}

TEST_F(AnimatedSpriteTest, PingPongReversesAtTheEnds)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(PINGPONG);

    sprite.advanceTime(2.0f);
    EXPECT_EQ(sprite.getFrame(), 2);

    // The last frame plays once more as the direction reverses, then the
    // animation steps backward.
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 2);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 1);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 0);

    // ...and reverses again at the start.
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 0);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 1);
}

TEST_F(AnimatedSpriteTest, SetTimeJumpsToAbsoluteTime)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(2.5f);

    sprite.setTime(1.25f);
    EXPECT_EQ(sprite.getFrame(), 1);
    EXPECT_FLOAT_EQ(sprite.getTime(), 1.25f);
}

TEST_F(AnimatedSpriteTest, SetFrameSetsFrameAndTime)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);

    sprite.setFrame(2);
    EXPECT_EQ(sprite.getFrame(), 2);
    EXPECT_FLOAT_EQ(sprite.getTime(), 2.0f);
    EXPECT_EQ(sprite.rect_.x, 20);
    EXPECT_EQ(sprite.offsetY_, 4);

    // Playback continues from the start of the selected frame.
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 0);
}

TEST_F(AnimatedSpriteTest, SetFrameBackwardCountsFramesAfterIt)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP, AnimatedSprite::DIR_BACKWARD);

    sprite.setFrame(0); // must terminate
    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_FLOAT_EQ(sprite.getTime(), 2.0f);
}

TEST_F(AnimatedSpriteTest, ServiceAdvancesTime)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.service(1.25f);

    EXPECT_EQ(sprite.getFrame(), 1);
    EXPECT_FLOAT_EQ(sprite.getTime(), 1.25f);
}

TEST_F(AnimatedSpriteTest, LoopWithZeroDurationFramesStaysOnCurrentFrame)
{
    Animation still;
    still.mode = Animation::MODE_LOOP;
    still.frames = {{1, 0.0f}};
    group->animations.push_back(still);

    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(3);
    sprite.service(0.016f); // must terminate

    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.rect_.x, 10);
    EXPECT_FLOAT_EQ(sprite.getTime(), 0.016f);
}

TEST_F(AnimatedSpriteTest, PingPongWithZeroDurationFramesStaysOnCurrentFrame)
{
    Animation still;
    still.mode = Animation::MODE_PINGPONG;
    still.frames = {{0, 0.0f}, {2, 0.0f}};
    group->animations.push_back(still);

    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(3);
    sprite.advanceTime(5.0f); // must terminate

    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.rect_.x, 0);
    EXPECT_FLOAT_EQ(sprite.getTime(), 5.0f);
}

// Subtracting a frame's duration from a float as large as 1e9 does not change
// it, so these would never return if the time were used up one frame at a time.

TEST_F(AnimatedSpriteTest, VeryLargeAdvanceOfLoopLandsOnTheRightFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);

    // 333,333,333 whole loops of 3 seconds, and 1 second more
    sprite.advanceTime(1.0e9f);
    EXPECT_EQ(sprite.getFrame(), 1);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 2);
}

TEST_F(AnimatedSpriteTest, VeryLargeAdvanceOfPingPongLandsOnTheRightFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(PINGPONG);

    // 166,666,666 whole round trips of 6 seconds, and 4 seconds more. A round
    // trip is frames 0 1 2 2 1 0, so the animation is on frame 1, going backward.
    sprite.advanceTime(1.0e9f);
    EXPECT_EQ(sprite.getFrame(), 1);
    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 0);
}

TEST_F(AnimatedSpriteTest, AdvancingByWholeLoopsKeepsThePositionInTheFrame)
{
    AnimatedSprite sprite(Sdlx::Surface{}, group);
    sprite.playAnimation(LOOP);
    sprite.advanceTime(1.5f);

    sprite.advanceTime(3000.0f);
    EXPECT_EQ(sprite.getFrame(), 1);

    // Still half a second into frame 1
    sprite.advanceTime(0.25f);
    EXPECT_EQ(sprite.getFrame(), 1);
    sprite.advanceTime(0.25f);
    EXPECT_EQ(sprite.getFrame(), 2);
}

// A default-constructed sprite has no animation group. Its animation functions
// assert in a debug build, so the release behavior (do nothing) can be tested
// only when asserts are disabled.

#if defined(NDEBUG)

TEST(AnimatedSpriteWithoutGroupTest, AnimationFunctionsDoNothing)
{
    AnimatedSprite sprite;

    sprite.playAnimation(1);
    sprite.advanceTime(1.0f);
    sprite.service(1.0f);
    sprite.setTime(2.0f);
    sprite.setFrame(1);

    EXPECT_EQ(sprite.getAnimation(), 0);
    EXPECT_EQ(sprite.getFrame(), 0);
    EXPECT_EQ(sprite.getTime(), 0.0f);
    EXPECT_EQ(sprite.rect_.w, 0);
    EXPECT_EQ(sprite.rect_.h, 0);
}

#endif // defined(NDEBUG)

TEST_F(AnimatedSpriteTest, AnimationGroupIsSharedBetweenSprites)
{
    AnimatedSprite a(Sdlx::Surface{}, group);
    AnimatedSprite b(Sdlx::Surface{}, group);
    a.playAnimation(LOOP);
    b.playAnimation(LOOP);

    a.advanceTime(1.0f);
    EXPECT_EQ(a.getFrame(), 1);
    EXPECT_EQ(b.getFrame(), 0);
}

TEST(AnimationGroupTest, ConstructorCopiesLists)
{
    AnimationGroup::ImageList images = {{SDL_Rect{0, 0, 1, 1}, 0, 0}};
    AnimationGroup::AnimationList animations(2);

    AnimationGroup group(images, animations);

    EXPECT_EQ(group.images.size(), 1u);
    EXPECT_EQ(group.animations.size(), 2u);
}
