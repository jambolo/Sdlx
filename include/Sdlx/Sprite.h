#pragma once

#include "Enums.h"
#include "Renderer.h"
#include "Texture.h"
#include "TextureAtlas.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace Sdlx {

//! A whole texture or a region of an atlas, drawn with a position, scale, rotation, flip and color.
//!
//! A Sprite shows a whole Texture or one region of a TextureAtlas. Create it from either, change what it shows with
//! setTexture, setRegion or setSource, and draw it with draw, passing the renderer of its texture on every call. It is
//! drawn at its position, with its scale, rotation, flip, and color and alpha modulation.
//!
//! The origin is the pivot: a point in source pixels, relative to the top-left corner of the source rectangle. An atlas
//! region gives its own origin. The position is where the pivot is drawn. Flip mirrors the image about the pivot, so
//! the pivot stays at the position. Rotation is clockwise, in degrees, about the pivot.
//!
//! The color and alpha modulation belong to the sprite. draw applies them to the texture for its own draw only, and
//! leaves the texture's own modulation as it was, so sprites that share a texture don't affect each other.
//!
//! A Sprite is a copyable value. It shares its texture, and keeps its own copies of the region's rectangle and origin,
//! so it can still be drawn after the atlas is destroyed. When the texture's renderer is destroyed, the texture becomes
//! empty and draw fails. A default-constructed Sprite is empty: draw fails.
//!
//! @warning    Draw a Sprite only on its renderer's thread.
class Sprite {
  public:
    Sprite() = default;

    //! Creates a sprite that shows a whole texture.
    explicit Sprite(Texture const &texture);

    //! Creates a sprite that shows a region of an atlas, given by index.
    Sprite(TextureAtlas const &atlas, std::size_t region);

    //! Creates a sprite that shows a region of an atlas, given by name.
    Sprite(TextureAtlas const &atlas, std::string_view name);

    //! Shows a whole texture.
    void setTexture(Texture const &texture);

    //! Shows a region of an atlas, given by index.
    bool setRegion(TextureAtlas const &atlas, std::size_t region);

    //! Shows a region of an atlas, given by name.
    bool setRegion(TextureAtlas const &atlas, std::string_view name);

    //! Shows a rectangle of a texture.
    void setSource(Texture const &texture, SDL_FRect const &rect, SDL_FPoint origin);

    //! Returns the texture.
    Texture const &getTexture() const noexcept;

    //! Returns the source rectangle.
    std::optional<SDL_FRect> getSourceRect() const noexcept;

    //! Sets where the pivot is drawn.
    void setPosition(float x, float y) noexcept;

    //! Returns where the pivot is drawn.
    SDL_FPoint getPosition() const noexcept;

    //! Sets the pivot.
    void setOrigin(float x, float y) noexcept;

    //! Returns the pivot.
    SDL_FPoint getOrigin() const noexcept;

    //! Sets the scale.
    bool setScale(float x, float y) noexcept;

    //! Returns the scale.
    SDL_FPoint getScale() const noexcept;

    //! Sets the rotation.
    void setRotation(double degrees) noexcept;

    //! Returns the rotation.
    double getRotation() const noexcept;

    //! Sets the flip.
    void setFlip(FlipMode flip) noexcept;

    //! Returns the flip.
    FlipMode getFlip() const noexcept;

    //! Sets the color modulation.
    void setColorMod(float r, float g, float b) noexcept;

    //! Sets the alpha modulation.
    void setAlphaMod(float alpha) noexcept;

    //! Returns the color and alpha modulation.
    SDL_FColor getColorMod() const noexcept;

    //! Draws the sprite.
    //!
    //! @see SDL_RenderTextureRotated, SDL_SetTextureColorModFloat, SDL_SetTextureAlphaModFloat
    bool draw(Renderer &renderer) const;

  private:
    mutable Texture texture_;
    std::optional<SDL_FRect> source_;
    SDL_FPoint origin_{0.0f, 0.0f};
    SDL_FPoint position_{0.0f, 0.0f};
    SDL_FPoint scale_{1.0f, 1.0f};
    double rotation_ = 0.0;
    FlipMode flip_ = FlipMode::NONE;
    SDL_FColor color_{1.0f, 1.0f, 1.0f, 1.0f};
};

//! A sequence of atlas regions, each shown for a duration.
//!
//! Create an animation with create, from a TextureAtlas and a list of frames, and play it with an AnimatedSprite. An
//! animation cannot be changed after it is created. create returns it as a `std::shared_ptr<SpriteAnimation const>`,
//! so any number of AnimatedSprites can share it.
//!
//! The animation copies the regions from the atlas and shares the atlas texture when it is created, so it outlives the
//! atlas, and later changes to the atlas don't affect it.
//!
//! The mode sets what happens at the end of the frame list. In the mode PING_PONG the play order is 0, 1, ..., n-1,
//! n-2, ..., 1 and then repeats: every frame is shown once per pass and the end frames are not doubled.
class SpriteAnimation {
  public:
    //! How the animation behaves at the end of the frame list.
    enum class Mode {
        LOOP,      //!< Start again at the first frame.
        ONCE,      //!< Stay on the last frame.
        PING_PONG, //!< Play forwards, then backwards, and repeat.
    };

    //! One frame of an animation.
    struct Frame {
        std::size_t region;                     //!< The index of the region in the atlas given to create.
        std::chrono::duration<double> duration; //!< The duration, finite and not negative.
    };

    //! Creates an animation.
    [[nodiscard]] static std::shared_ptr<SpriteAnimation const>
    create(TextureAtlas const &atlas, std::vector<Frame> const &frames, Mode mode = Mode::LOOP);

    //! Returns the mode.
    Mode getMode() const noexcept;

    //! Returns the frames.
    std::vector<Frame> const &getFrames() const noexcept;

    //! Returns the number of frames.
    std::size_t getFrameCount() const noexcept;

    //! Returns the region of a frame.
    TextureAtlas::Region const &getFrameRegion(std::size_t index) const;

    //! Returns the texture.
    Texture const &getTexture() const noexcept;

    //! Returns the duration of one forward pass.
    std::chrono::duration<double> getDuration() const noexcept;

    //! Returns the duration of one cycle.
    std::chrono::duration<double> getCycleDuration() const noexcept;

    //! Returns the frame shown at a time.
    std::size_t frameAt(std::chrono::duration<double> time) const noexcept;

  private:
    SpriteAnimation(TextureAtlas const &atlas, std::vector<Frame> const &frames, Mode mode);

    Mode mode_;
    std::vector<Frame> frames_;
    std::vector<TextureAtlas::Region> regions_;
    std::vector<double> starts_; // The start of each frame, in seconds
    double duration_;            // In seconds
    double cycle_;               // In seconds
    Texture texture_;
};

//! A Sprite that plays a SpriteAnimation.
//!
//! An AnimatedSprite shows the current frame of its animation. Move the animation forward with advance, by the time
//! that has passed, and draw the sprite as any Sprite. play, pause, restart, seekTime and seekFrame control playback.
//!
//! @code{.cpp}
//! using namespace std::chrono_literals;
//! AnimatedSprite hero(SpriteAnimation::create(atlas, {{first, 100ms}, {first + 1, 100ms}, {first + 2, 100ms}}));
//! hero.setPosition(100.0f, 100.0f);
//! // Each frame of the main loop:
//! hero.advance(now - last); // the time since the last frame, from std::chrono::steady_clock
//! hero.draw(renderer);
//! @endcode
//!
//! An AnimatedSprite is a copyable value without virtual functions. Copies share the animation, and each has its own
//! time and play state. The texture, source rectangle and origin of the Sprite always show the region of the current
//! frame, so Sprite::draw, also through a Sprite reference, draws the current frame. Changes made with the inherited
//! setTexture, setRegion, setSource and setOrigin are overwritten at the next frame change.
class AnimatedSprite : public Sprite {
  public:
    AnimatedSprite() = default;

    //! Creates a sprite that plays an animation.
    explicit AnimatedSprite(std::shared_ptr<SpriteAnimation const> animation);

    //! Sets the animation.
    void setAnimation(std::shared_ptr<SpriteAnimation const> animation);

    //! Returns the animation.
    std::shared_ptr<SpriteAnimation const> const &getAnimation() const noexcept;

    //! Resumes playing.
    void play() noexcept;

    //! Pauses playing.
    void pause() noexcept;

    //! Tests whether the animation is playing.
    bool isPlaying() const noexcept;

    //! Goes to the start of the animation and plays it.
    void restart();

    //! Moves the animation forward.
    void advance(std::chrono::duration<double> elapsed);

    //! Goes to a time in the animation.
    bool seekTime(std::chrono::duration<double> time);

    //! Goes to the start of a frame.
    bool seekFrame(std::size_t index);

    //! Returns the time within the cycle.
    std::chrono::duration<double> getTime() const noexcept;

    //! Returns the index of the current frame.
    std::size_t getFrameIndex() const noexcept;

    //! Tests whether a ONCE animation has reached its end.
    bool isFinished() const noexcept;

  private:
    void applyFrame();
    void setTime(double time);

    std::shared_ptr<SpriteAnimation const> animation_;
    double time_ = 0.0; // In seconds
    std::size_t frame_ = 0;
    bool playing_ = true;
};

} // namespace Sdlx
