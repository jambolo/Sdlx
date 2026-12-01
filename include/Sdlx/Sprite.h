#pragma once

#include "Renderer.h"
#include "Texture.h"
#include "TextureAtlas.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace Sdlx
{

//! Draws one atlas region, or a whole texture, with a Renderer.
//!
//! A Sprite is a copyable value class. It holds a share of a Texture plus copies of the region's rectangle and
//! origin, so it outlives the atlas it was made from. The renderer is passed to draw on every call because Renderer
//! is move-only and so cannot be stored.
//!
//! The color and alpha mod belong to the texture, which other sprites, the atlas and the application share. draw sets
//! the mod of the sprite and restores the mod of the texture afterwards. The mod is captured when the draw is queued,
//! so the restore cannot affect the queued draw.
//!
//! The position is where the pivot is drawn. Flip mirrors the image about the pivot, so the pivot pixel stays at the
//! position. Rotation is clockwise, in degrees, about the pivot.
class Sprite
{
  public:
    //! Creates an empty sprite: draw fails.
    Sprite() = default;

    //! Creates a sprite showing the whole texture, with the origin {0, 0}.
    explicit Sprite(Texture const &texture);

    //! Creates a sprite showing a region of an atlas, given by index.
    Sprite(TextureAtlas const &atlas, std::size_t region);

    //! Creates a sprite showing a region of an atlas, given by name.
    Sprite(TextureAtlas const &atlas, std::string_view name);

    //! Shows the whole texture, and resets the origin to {0, 0}.
    void setTexture(Texture const &texture);

    //! Shows a region of an atlas, given by index: replaces the texture, the source rectangle and the origin.
    bool setRegion(TextureAtlas const &atlas, std::size_t region);

    //! Shows a region of an atlas, given by name: replaces the texture, the source rectangle and the origin.
    bool setRegion(TextureAtlas const &atlas, std::string_view name);

    //! Shows a rectangle of a texture: replaces the texture, the source rectangle and the origin.
    void setSource(Texture const &texture, SDL_FRect const &rect, SDL_FPoint origin);

    //! Returns the texture.
    Texture const &getTexture() const noexcept;

    //! Returns the source rectangle.
    std::optional<SDL_FRect> getSourceRect() const noexcept;

    //! Sets where the pivot is drawn.
    void setPosition(float x, float y) noexcept;

    //! Returns where the pivot is drawn.
    SDL_FPoint getPosition() const noexcept;

    //! Sets the pivot, in source pixels.
    void setOrigin(float x, float y) noexcept;

    //! Returns the pivot, in source pixels.
    SDL_FPoint getOrigin() const noexcept;

    //! Sets the scale.
    bool setScale(float x, float y) noexcept;

    //! Returns the scale.
    SDL_FPoint getScale() const noexcept;

    //! Sets the rotation, clockwise about the pivot.
    void setRotation(double degrees) noexcept;

    //! Returns the rotation, in degrees.
    double getRotation() const noexcept;

    //! Sets the flip, which mirrors the image about the pivot.
    void setFlip(SDL_FlipMode flip) noexcept;

    //! Returns the flip.
    SDL_FlipMode getFlip() const noexcept;

    //! Sets the color mod.
    void setColorMod(float r, float g, float b) noexcept;

    //! Sets the alpha mod.
    void setAlphaMod(float alpha) noexcept;

    //! Returns the color mod as {r, g, b, alpha}.
    SDL_FColor getColorMod() const noexcept;

    //! Draws the sprite.
    //!
    //! @see SDL_RenderTextureRotated
    bool draw(Renderer &renderer) const;

  private:
    mutable Texture texture_;
    std::optional<SDL_FRect> source_;
    SDL_FPoint origin_{0.0f, 0.0f};
    SDL_FPoint position_{0.0f, 0.0f};
    SDL_FPoint scale_{1.0f, 1.0f};
    double rotation_ = 0.0;
    SDL_FlipMode flip_ = SDL_FLIP_NONE;
    SDL_FColor color_{1.0f, 1.0f, 1.0f, 1.0f};
};

//! An immutable sequence of atlas regions with durations, shared as std::shared_ptr<SpriteAnimation const>.
//!
//! The animation copies the regions from the atlas and shares the atlas texture when it is created, so it outlives the
//! atlas. In the mode PING_PONG the play order is 0, 1, ..., n-1, n-2, ..., 1 and then repeats: every frame is shown
//! once per pass and the end frames are not doubled.
class SpriteAnimation
{
  public:
    //! How the animation behaves at the end of the frame list.
    enum class Mode
    {
        LOOP,      //!< Start again at the first frame.
        ONCE,      //!< Hold the last frame.
        PING_PONG, //!< Play forwards, then backwards, and repeat.
    };

    //! One frame of the animation.
    struct Frame
    {
        std::size_t region; //!< The index of the region in the atlas given to create.
        double duration;    //!< The duration in seconds, finite and not negative.
    };

    //! Creates an animation.
    [[nodiscard]] static std::shared_ptr<SpriteAnimation const> create(TextureAtlas const &atlas,
                                                                     std::vector<Frame> const &frames,
                                                                     Mode mode = Mode::LOOP);

    //! Returns the mode.
    Mode getMode() const noexcept;

    //! Returns the frames.
    std::vector<Frame> const &getFrames() const noexcept;

    //! Returns the number of frames.
    std::size_t getFrameCount() const noexcept;

    //! Returns the region of a frame, which is a copy taken from the atlas.
    TextureAtlas::Region const &getFrameRegion(std::size_t index) const;

    //! Returns the texture, a share of the atlas texture taken when the animation was created.
    Texture const &getTexture() const noexcept;

    //! Returns the sum of the durations, which is one forward pass.
    double getDuration() const noexcept;

    //! Returns the duration of one cycle.
    double getCycleDuration() const noexcept;

    //! Returns the index of the frame shown at a time.
    std::size_t frameAt(double time) const noexcept;

  private:
    SpriteAnimation(TextureAtlas const &atlas, std::vector<Frame> const &frames, Mode mode);

    Mode mode_;
    std::vector<Frame> frames_;
    std::vector<TextureAtlas::Region> regions_;
    std::vector<double> starts_;
    double duration_;
    double cycle_;
    Texture texture_;
};

//! A Sprite that plays a SpriteAnimation.
//!
//! AnimatedSprite is a copyable value class without virtual functions, and copies share the animation. It keeps the
//! texture, source rectangle and origin of the Sprite equal to the region of the current frame, so Sprite::draw, also
//! through a Sprite reference, draws the current frame. The inherited setTexture, setRegion, setSource and setOrigin
//! are overwritten at the next frame change.
class AnimatedSprite : public Sprite
{
  public:
    //! Creates a sprite without an animation: draw fails.
    AnimatedSprite() = default;

    //! Creates a sprite that plays an animation from time 0.
    explicit AnimatedSprite(std::shared_ptr<SpriteAnimation const> animation);

    //! Sets the animation, at time 0 and playing.
    void setAnimation(std::shared_ptr<SpriteAnimation const> animation);

    //! Returns the animation.
    std::shared_ptr<SpriteAnimation const> const &getAnimation() const noexcept;

    //! Resumes advancing.
    void play() noexcept;

    //! Stops advancing: advance does nothing until play or restart.
    void pause() noexcept;

    //! Returns true if advance moves the animation.
    bool isPlaying() const noexcept;

    //! Goes to time 0 and plays.
    void restart();

    //! Moves the animation forward.
    void advance(double seconds);

    //! Goes to a time in the cycle (reduced like advance).
    bool seekTime(double seconds);

    //! Goes to the start of a frame in the forward pass.
    bool seekFrame(std::size_t index);

    //! Returns the position within the cycle, in seconds.
    double getTime() const noexcept;

    //! Returns the index of the current frame in the frames of the animation.
    std::size_t getFrameIndex() const noexcept;

    //! Returns true if the animation is ONCE and has reached its end.
    bool isFinished() const noexcept;

  private:
    void applyFrame();
    void setTime(double time);

    std::shared_ptr<SpriteAnimation const> animation_;
    double time_ = 0.0;
    std::size_t frame_ = 0;
    bool playing_ = true;
};

} // namespace Sdlx
