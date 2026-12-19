#include "Sprite.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <utility>

namespace Sdlx {

//! @details The sprite shares the texture. Its origin is {0, 0}, the top-left corner of the texture.
//! @param texture The texture
Sprite::Sprite(Texture const &texture) { setTexture(texture); }

//! @details The sprite shares the atlas texture, and copies the rectangle and origin of the region. If the index is
//! invalid, the sprite is empty; call SDL_GetError for the reason.
//! @param atlas The atlas
//! @param region The index of the region
Sprite::Sprite(TextureAtlas const &atlas, std::size_t region) { setRegion(atlas, region); }

//! @details The sprite shares the atlas texture, and copies the rectangle and origin of the region. If no region has
//! the name, the sprite is empty; call SDL_GetError for the reason.
//! @param atlas The atlas
//! @param name The name of the region
Sprite::Sprite(TextureAtlas const &atlas, std::string_view name) { setRegion(atlas, name); }

//! @details The origin becomes {0, 0}, the top-left corner of the texture. The position, scale, rotation, flip and
//! modulation stay as they are.
//! @param texture The texture
void Sprite::setTexture(Texture const &texture) {
    texture_ = texture;
    source_.reset();
    origin_ = SDL_FPoint{0.0f, 0.0f};
}

//! @details It replaces the texture, the source rectangle and the origin with those of the region; the position,
//! scale, rotation, flip and modulation stay as they are. If the index is invalid, it fails and nothing changes.
//! @param atlas The atlas
//! @param region The index of the region
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Sprite::setRegion(TextureAtlas const &atlas, std::size_t region) {
    TextureAtlas::Region const *r = atlas.getRegion(region);
    if (!r) {
        SDL_SetError("Invalid atlas region");
        return false;
    }
    setSource(atlas.getTexture(), r->rect, r->origin);
    return true;
}

//! @details It replaces the texture, the source rectangle and the origin with those of the region; the position,
//! scale, rotation, flip and modulation stay as they are. If no region has the name, it fails and nothing changes.
//! @param atlas The atlas
//! @param name The name of the region
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Sprite::setRegion(TextureAtlas const &atlas, std::string_view name) {
    TextureAtlas::Region const *r = atlas.getRegion(name);
    if (!r) {
        SDL_SetError("Unknown atlas region '%.*s'", static_cast<int>(name.size()), name.data());
        return false;
    }
    setSource(atlas.getTexture(), r->rect, r->origin);
    return true;
}

//! @details It replaces the texture, the source rectangle and the origin. The rectangle is not checked against the
//! size of the texture. The position, scale, rotation, flip and modulation stay as they are.
//! @param texture The texture
//! @param rect The source rectangle, in texture pixels
//! @param origin The pivot, in pixels relative to the top-left corner of the rectangle
void Sprite::setSource(Texture const &texture, SDL_FRect const &rect, SDL_FPoint origin) {
    texture_ = texture;
    source_ = rect;
    origin_ = origin;
}

//! @details The sprite shares the texture with the Texture or atlas it was given.
//! @return The texture, which is empty for an empty sprite.
Texture const &Sprite::getTexture() const noexcept { return texture_; }

//! @details It is the part of the texture that the sprite shows.
//! @return The source rectangle, in texture pixels, or std::nullopt when the sprite shows the whole texture.
std::optional<SDL_FRect> Sprite::getSourceRect() const noexcept { return source_; }

//! @details The position is in the renderer's coordinates. It is {0, 0} by default.
//! @param x,y The position of the pivot
void Sprite::setPosition(float x, float y) noexcept { position_ = SDL_FPoint{x, y}; }

//! @details The position is in the renderer's coordinates.
//! @return The position of the pivot.
SDL_FPoint Sprite::getPosition() const noexcept { return position_; }

//! @details The pivot is in source pixels, relative to the top-left corner of the source rectangle; it may lie outside
//! the rectangle. It stays until the next change of texture or region.
//! @param x,y The pivot
void Sprite::setOrigin(float x, float y) noexcept { origin_ = SDL_FPoint{x, y}; }

//! @details The pivot is in source pixels, relative to the top-left corner of the source rectangle.
//! @return The pivot.
SDL_FPoint Sprite::getOrigin() const noexcept { return origin_; }

//! @details The scale multiplies the size of the source rectangle. It fails, leaving the scale unchanged and setting
//! no error, unless both values are finite and greater than 0.
//! @param x The horizontal scale
//! @param y The vertical scale
//! @return true on success, false on failure.
bool Sprite::setScale(float x, float y) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !(x > 0.0f) || !(y > 0.0f)) {
        return false;
    }
    scale_ = SDL_FPoint{x, y};
    return true;
}

//! @details The scale multiplies the size of the source rectangle.
//! @return The scale, which is {1, 1} by default.
SDL_FPoint Sprite::getScale() const noexcept { return scale_; }

//! @details The sprite is rotated clockwise about the pivot.
//! @param degrees The angle, in degrees
void Sprite::setRotation(double degrees) noexcept { rotation_ = degrees; }

//! @details The sprite is rotated clockwise about the pivot.
//! @return The rotation, in degrees, which is 0 by default.
double Sprite::getRotation() const noexcept { return rotation_; }

//! @details The image is mirrored about the pivot, so the pivot stays at the position.
//! @param flip The flip mode
void Sprite::setFlip(FlipMode flip) noexcept { flip_ = flip; }

//! @details The image is mirrored about the pivot.
//! @return The flip, which is FlipMode::NONE by default.
FlipMode Sprite::getFlip() const noexcept { return flip_; }

//! @details Each color component of the image is multiplied by the matching value when the sprite is drawn. The values
//! are stored as given, and are clamped when rendering. The texture's own modulation is not changed.
//! @param r The red modulation
//! @param g The green modulation
//! @param b The blue modulation
void Sprite::setColorMod(float r, float g, float b) noexcept {
    color_.r = r;
    color_.g = g;
    color_.b = b;
}

//! @details The alpha of the image is multiplied by the value when the sprite is drawn. The value is stored as given,
//! and is clamped when rendering. The texture's own modulation is not changed.
//! @param alpha The alpha modulation
void Sprite::setAlphaMod(float alpha) noexcept { color_.a = alpha; }

//! @details The alpha modulation is in the a field.
//! @return The modulation, which is {1, 1, 1, 1} by default.
SDL_FColor Sprite::getColorMod() const noexcept { return color_; }

//! @details It draws the source rectangle at the position, with the sprite's scale, rotation, flip and modulation.
//! The sprite's modulation applies to this draw only: afterwards, the texture has its previous modulation again.
//!
//! It fails, drawing nothing, if the renderer is empty, if the texture is empty, or if the texture was not created
//! with this renderer.
//! @param renderer The renderer of the texture
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Sprite::draw(Renderer &renderer) const {
    if (!renderer.get()) {
        return SDL_InvalidParamError("renderer");
    }
    if (!texture_.get()) {
        return SDL_InvalidParamError("texture");
    }
    if (SDL_GetRendererFromTexture(texture_.get()) != renderer.get()) {
        return SDL_SetError("Texture was not created with this renderer");
    }
    SDL_FRect src{0.0f, 0.0f, 0.0f, 0.0f};
    if (source_) {
        src = *source_;
    } else if (!texture_.getSize(src.w, src.h)) {
        return false;
    }
    bool const flipX = flip_ == FlipMode::HORIZONTAL || flip_ == FlipMode::HORIZONTAL_AND_VERTICAL;
    bool const flipY = flip_ == FlipMode::VERTICAL || flip_ == FlipMode::HORIZONTAL_AND_VERTICAL;
    float const ox = flipX ? src.w - origin_.x : origin_.x;
    float const oy = flipY ? src.h - origin_.y : origin_.y;
    SDL_FPoint const pivot{ox * scale_.x, oy * scale_.y};
    SDL_FRect const dst{position_.x - pivot.x, position_.y - pivot.y, src.w * scale_.x, src.h * scale_.y};

    float oldR = 1.0f;
    float oldG = 1.0f;
    float oldB = 1.0f;
    float oldA = 1.0f;
    texture_.getColorModFloat(oldR, oldG, oldB);
    texture_.getAlphaModFloat(oldA);
    texture_.setColorModFloat(color_.r, color_.g, color_.b);
    texture_.setAlphaModFloat(color_.a);
    bool const result = renderer.drawTextureRotated(texture_, &src, &dst, rotation_, &pivot, flip_);
    texture_.setColorModFloat(oldR, oldG, oldB);
    texture_.setAlphaModFloat(oldA);
    return result;
}

// Copies the regions, and computes the start time of each frame and the cycle duration. create has checked the
// arguments.
SpriteAnimation::SpriteAnimation(TextureAtlas const &atlas, std::vector<Frame> const &frames, Mode mode)
    : mode_(mode), frames_(frames), duration_(0.0), cycle_(0.0), texture_(atlas.getTexture()) {
    regions_.reserve(frames_.size());
    starts_.reserve(frames_.size());
    for (Frame const &frame : frames_) {
        regions_.push_back(*atlas.getRegion(frame.region));
        starts_.push_back(duration_);
        duration_ += frame.duration.count();
    }
    cycle_ = duration_;
    if (mode_ == Mode::PING_PONG && frames_.size() >= 2) {
        cycle_ = 2.0 * duration_ - frames_.front().duration.count() - frames_.back().duration.count();
    }
}

//! @details The animation copies the frames and their regions, and shares the atlas texture. It fails if there are no
//! frames, a region index is not less than the atlas's region count, or a duration is negative or not finite.
//! @param atlas The atlas holding the regions
//! @param frames The frames, in play order
//! @param mode What happens at the end of the frame list
//! @return The animation, or nullptr on failure; call SDL_GetError for the reason.
std::shared_ptr<SpriteAnimation const> SpriteAnimation::create(TextureAtlas const &atlas,
                                                               std::vector<Frame> const &frames, Mode mode) {
    if (frames.empty()) {
        SDL_SetError("Animation has no frames");
        return nullptr;
    }
    for (Frame const &frame : frames) {
        if (frame.region >= atlas.getRegionCount()) {
            SDL_SetError("Invalid atlas region");
            return nullptr;
        }
        if (!std::isfinite(frame.duration.count()) || frame.duration.count() < 0.0) {
            SDL_SetError("Invalid frame duration");
            return nullptr;
        }
    }
    return std::shared_ptr<SpriteAnimation const>(new SpriteAnimation(atlas, frames, mode));
}

//! @details It is fixed when the animation is created.
//! @return The mode.
SpriteAnimation::Mode SpriteAnimation::getMode() const noexcept { return mode_; }

//! @details They are the frames given to create, in play order.
//! @return The frames.
std::vector<SpriteAnimation::Frame> const &SpriteAnimation::getFrames() const noexcept { return frames_; }

//! @details An animation has at least one frame.
//! @return The number of frames.
std::size_t SpriteAnimation::getFrameCount() const noexcept { return frames_.size(); }

//! @details The region was copied from the atlas when the animation was created.
//! @param index The index of the frame, which must be less than the frame count
//! @return The region of the frame.
TextureAtlas::Region const &SpriteAnimation::getFrameRegion(std::size_t index) const {
    assert(index < regions_.size());
    return regions_[index];
}

//! @details It is the atlas texture, shared when the animation was created.
//! @return The texture.
Texture const &SpriteAnimation::getTexture() const noexcept { return texture_; }

//! @details It is the sum of the frame durations.
//! @return The duration of one forward pass.
std::chrono::duration<double> SpriteAnimation::getDuration() const noexcept {
    return std::chrono::duration<double>(duration_);
}

//! @details It is the duration for LOOP and ONCE, and the forward and backward passes together for PING_PONG.
//! @return The duration of one cycle.
std::chrono::duration<double> SpriteAnimation::getCycleDuration() const noexcept {
    return std::chrono::duration<double>(cycle_);
}

//! @details The time wraps around the cycle for LOOP and PING_PONG; for ONCE, a time past the end gives the last
//! frame. A time that is negative or not a number counts as 0.
//! @param time The time from the start of the animation
//! @return The index of the frame in the frames of the animation.
std::size_t SpriteAnimation::frameAt(std::chrono::duration<double> time) const noexcept {
    std::size_t const n = frames_.size();
    double t = time.count();
    if (!(t > 0.0)) {
        t = 0.0;
    }
    if (mode_ != Mode::ONCE && cycle_ > 0.0 && t > cycle_) {
        t = std::fmod(t, cycle_);
    }
    if (duration_ <= 0.0) {
        return mode_ == Mode::ONCE ? n - 1 : 0;
    }
    if (t < duration_) {
        return static_cast<std::size_t>(std::upper_bound(starts_.begin(), starts_.end(), t) - starts_.begin()) - 1;
    }
    if (mode_ == Mode::ONCE) {
        return n - 1;
    }
    if (mode_ == Mode::LOOP || n < 2) {
        return 0;
    }
    double const s = starts_[n - 1] - (t - duration_);
    auto const k = static_cast<std::size_t>(std::lower_bound(starts_.begin(), starts_.end(), s) - starts_.begin());
    return k == 0 ? 0 : k - 1;
}

//! @details The sprite starts at time 0, playing, and shows the frame at that time.
//! @param animation The animation, or nullptr for none
AnimatedSprite::AnimatedSprite(std::shared_ptr<SpriteAnimation const> animation) { setAnimation(std::move(animation)); }

//! @details The sprite goes to time 0, plays, and shows the frame at that time. nullptr removes the animation and the
//! texture, so draw fails. The position, scale, rotation, flip and modulation stay as they are.
//! @param animation The animation, or nullptr for none
void AnimatedSprite::setAnimation(std::shared_ptr<SpriteAnimation const> animation) {
    animation_ = std::move(animation);
    time_ = 0.0;
    playing_ = true;
    if (!animation_) {
        frame_ = 0;
        setTexture(Texture{});
        return;
    }
    frame_ = animation_->frameAt(std::chrono::duration<double>::zero());
    applyFrame();
}

//! @details Copies of the sprite share it.
//! @return The animation, which is empty if there is none.
std::shared_ptr<SpriteAnimation const> const &AnimatedSprite::getAnimation() const noexcept { return animation_; }

//! @details advance moves the animation again. It does not rewind a finished ONCE animation; restart does.
void AnimatedSprite::play() noexcept { playing_ = true; }

//! @details advance does nothing until play or restart is called. The sprite keeps showing the current frame, and
//! seekTime and seekFrame still work.
void AnimatedSprite::pause() noexcept { playing_ = false; }

//! @details A sprite plays unless it is paused, also when its ONCE animation has finished (see isFinished).
//! @return true if advance moves the animation.
bool AnimatedSprite::isPlaying() const noexcept { return playing_; }

//! @details It also rewinds a finished ONCE animation. Without an animation, it only makes the sprite play.
void AnimatedSprite::restart() {
    playing_ = true;
    if (animation_) {
        setTime(0.0);
    }
}

//! @details Call it with the time that has passed, usually once per frame of the main loop. Any std::chrono duration
//! converts to the parameter, such as the difference of two std::chrono::steady_clock times. The time wraps around the
//! cycle for LOOP and PING_PONG, and stops at the end for ONCE. The sprite then shows the frame at the new time.
//!
//! It does nothing if the sprite is paused, if it has no animation, if the duration of the animation is 0, or if the
//! time is negative or not finite. The cost does not depend on the size of the step.
//! @param elapsed The time to advance
void AnimatedSprite::advance(std::chrono::duration<double> elapsed) {
    double const seconds = elapsed.count();
    if (!playing_ || !animation_ || !std::isfinite(seconds) || seconds < 0.0 ||
        animation_->getDuration().count() <= 0.0) {
        return;
    }
    setTime(time_ + seconds);
}

//! @details The time is reduced as advance reduces it: it wraps around the cycle for LOOP and PING_PONG, and stops at
//! the end for ONCE. It works also while the sprite is paused, and does not change whether it plays.
//!
//! It fails, changing nothing and setting no error, if there is no animation or the time is negative or not finite.
//! @param time The time from the start of the animation
//! @return true on success, false on failure.
bool AnimatedSprite::seekTime(std::chrono::duration<double> time) {
    double const seconds = time.count();
    if (!animation_ || !std::isfinite(seconds) || seconds < 0.0) {
        return false;
    }
    setTime(seconds);
    return true;
}

//! @details The time becomes the start of the frame in the forward pass. It works also while the sprite is paused, and
//! does not change whether it plays.
//!
//! It fails, changing nothing and setting no error, if there is no animation or the index is not less than the frame
//! count.
//! @param index The index of the frame in the frames of the animation
//! @return true on success, false on failure.
bool AnimatedSprite::seekFrame(std::size_t index) {
    if (!animation_ || index >= animation_->getFrameCount()) {
        return false;
    }
    double start = 0.0;
    std::vector<SpriteAnimation::Frame> const &frames = animation_->getFrames();
    for (std::size_t i = 0; i < index; ++i) {
        start += frames[i].duration.count();
    }
    setTime(start);
    return true;
}

//! @details For LOOP and PING_PONG it is less than the cycle duration; for ONCE it stops at the duration.
//! @return The position within the cycle.
std::chrono::duration<double> AnimatedSprite::getTime() const noexcept { return std::chrono::duration<double>(time_); }

//! @details It is an index in the frames of the animation.
//! @return The index of the current frame, or 0 without an animation.
std::size_t AnimatedSprite::getFrameIndex() const noexcept { return frame_; }

//! @details It is false for LOOP and PING_PONG animations, and without an animation.
//! @return true if the animation is ONCE and has reached its end.
bool AnimatedSprite::isFinished() const noexcept {
    return animation_ && animation_->getMode() == SpriteAnimation::Mode::ONCE &&
           time_ >= animation_->getDuration().count();
}

// Copies the region of the current frame and the texture of the animation into the base Sprite.
void AnimatedSprite::applyFrame() {
    TextureAtlas::Region const &region = animation_->getFrameRegion(frame_);
    setSource(animation_->getTexture(), region.rect, region.origin);
}

// Reduces the time to the cycle (fmod for LOOP and PING_PONG, a clamp to the duration for ONCE), so any step takes
// constant time, then applies the frame shown at that time if it changed.
void AnimatedSprite::setTime(double time) {
    double const cycle = animation_->getCycleDuration().count();
    if (animation_->getMode() == SpriteAnimation::Mode::ONCE) {
        time_ = std::min(time, animation_->getDuration().count());
    } else {
        time_ = cycle > 0.0 ? std::fmod(time, cycle) : 0.0;
    }
    std::size_t const frame = animation_->frameAt(std::chrono::duration<double>(time_));
    if (frame != frame_) {
        frame_ = frame;
        applyFrame();
    }
}

} // namespace Sdlx
