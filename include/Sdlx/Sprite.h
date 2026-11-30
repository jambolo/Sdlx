#pragma once

#include "Sdlx.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <memory>
#include <vector>

namespace Sdlx
{

class SpriteAnimationGroup;

//! A sprite.
//!
//! A sprite is a 2D rectangular image that has a location on the display. The
//! image is generally implemented as a sub-region of a "sheet". The sprite also
//! has an origin specified as an offset from the UL corner.
//!
//! The sprite keeps a copy of its sheet Surface, so an owned sheet lives as long
//! as the sprite and its copies. A sprite made from a borrowed Surface keeps only
//! a borrowed handle, and draws nothing once SDL frees that sheet. After SDL_Quit
//! the sheet reads as empty, and draw returns false.

class Sprite
{
  public:
    //! Creates a sprite with no sheet.
    Sprite();

    //! Creates a sprite from a sheet.
    Sprite(Surface const &sheet, SDL_Rect const &rect = SDL_Rect{0, 0, 0, 0}, int offsetX = 0, int offsetY = 0,
           float x = 0, float y = 0);

    //! Destroys the sprite.
    virtual ~Sprite() = default;

    //! Draws the sprite.
    virtual bool draw(Surface &dst) const;

    float x_;       //!< The x coordinate of the sprite's origin on the display
    float y_;       //!< The y coordinate of the sprite's origin on the display
    SDL_Rect rect_; //!< Location and size of the sprite in the image
    int offsetX_;   //!< Horizontal offset from the UL corner to the sprite's origin
    int offsetY_;   //!< Vertical offset from the UL corner to the sprite's origin

  private:
    Surface sheet_; // The sheet containing the sprite's image
};

//! An animated sprite.
//!
//! This class is a sprite whose image is animated. Animations are basically a
//! list of frames on a sheet and the durations for each frame. An animated
//! sprite can have several different animations, though all frames of the
//! animation must come from a single sheet. The animations can stop on the last
//! frame, can loop, or can play back and forth ( "ping-pong" ).
//!
//! Animation group
//!
//! An animation "group" consists of a list of animations and a list of all the
//! images to used in the animations. The images are all sub-regions of a single
//! sheet. The animations reference the list of images, and an image can be used
//! in several animations and even multiple times in a single animation.
//!
//! Animation
//!
//! An animation is simply a list of frames and a mode that determines what to
//! do when the end of the list of frames is reached. Each frame contains the
//! index of its image (in the image list) and its duration.

class AnimatedSprite : public Sprite
{
    friend class SpriteFactory;

  public:
    //! The direction of playback.
    enum Direction
    {
        DIR_FORWARD, //!< Play the animation forward
        DIR_BACKWARD //!< Play the animation backward
    };

    //! A frame of an animation.
    struct Frame
    {
        int index = 0;     //!< The index of the image in the image list
        float time = 0.0f; //!< The duration of the frame
    };

    //! An animation.
    struct Animation
    {
        //! A vector of animation frames.
        typedef std::vector<Frame> FrameList;

        //! The behavior of an animation when it reaches the end of the animation.
        enum Mode
        {
            MODE_ONCE,    //!< Freeze on the last frame
            MODE_LOOP,    //!< Loop forever
            MODE_PINGPONG //!< When the beginning or end is reached, reverse direction
        };

        Mode mode = MODE_ONCE; //!< Looping behavior
        FrameList frames;      //!< The frames of the animation
    };

    //! A set of animations using a common sheet.
    struct AnimationGroup
    {
        //! An image of the group: a sub-region of the sheet.
        struct Image
        {
            SDL_Rect rect = {0, 0, 0, 0}; //!< Location and size within the sheet
            int offsetX = 0;              //!< Offset to the sprite's origin from the UL corner of the
                                          //!< sprite (x)
            int offsetY = 0;              //!< Offset to the sprite's origin from the UL corner of the
                                          //!< sprite (y)
        };

        typedef std::vector<Image> ImageList;         //!< A vector of images
        typedef std::vector<Animation> AnimationList; //!< A vector of animations

        //! Creates a group with no images and no animations.
        AnimationGroup()
        {
        }

        //! Creates a group from a list of images and a list of animations.
        AnimationGroup(ImageList const &images, AnimationList const &animations);

        ImageList images;         //!< All the images used in the group
        AnimationList animations; //!< All the animations in this group
    };

    //! Creates an animated sprite with no animation group, so its animation functions do nothing.
    AnimatedSprite();

    //! Creates an animated sprite that starts on the first frame of the first animation.
    AnimatedSprite(Surface const &sheet, std::shared_ptr<AnimationGroup const> animations, float x = 0, float y = 0);

    //! Destroys the animated sprite.
    virtual ~AnimatedSprite() = default;

    //! Starts an animation.
    void playAnimation(int index, Direction direction = DIR_FORWARD);

    //! Advances the animation by an amount of time.
    void advanceTime(float elapsed);

    //! Sets the animation time to an absolute value.
    void setTime(float time);

    //! Sets the current animation to a specific frame.
    void setFrame(int index);

    //! Returns the index of the current animation.
    //! @return The animation index.
    int getAnimation() const
    {
        return currentAnimation_;
    }

    //! Returns the current time.
    //! @return The time in seconds.
    float getTime() const
    {
        return time_;
    }

    //! Returns the index of the current animation frame.
    //! @return The frame index.
    int getFrame() const
    {
        return currentFrame_;
    }

    //! Updates the animation by the time that has elapsed since the last call.
    void service(float elapsedTime);

    //! Draws the current image of the animation.
    bool draw(Surface &dst) const override;

  private:
    // Returns the current animation, or 0 if there is none
    Animation const *currentAnimation() const;

    // Sets the image location, size and offset according to the current frame
    void updateImage();

    std::shared_ptr<AnimationGroup const> animations_; // The animation group, shared with other sprites
    int currentAnimation_;                             // The index of the current animation
    int currentFrame_;                                 // The index of the current frame
    float time_;                                       // The current position of the animation
    float frameTime_;                                  // The time from the start of the current frame
    Direction direction_;                              // The direction that the animation is playing
};

//! Creates sprites from description files.
//!
//! @note	Not yet implemented. The load functions currently return 0.

class SpriteFactory
{
  public:
    //! Creates a sprite described by a file.
    Sprite *loadSprite(char const *filename);

    //! Creates an animated sprite described by a file.
    AnimatedSprite *loadAnimatedSprite(char const *filename);
};

} // namespace Sdlx
