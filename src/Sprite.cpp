#include "Sprite.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>

namespace Sdlx
{

//! @param	texture		The texture
Sprite::Sprite(Texture const &texture)
{
    setTexture(texture);
}

//! @details The sprite is empty if the index is invalid; SDL_GetError then gives "Invalid atlas region".
//! @param	atlas		The atlas
//! @param	region		The index of the region
Sprite::Sprite(TextureAtlas const &atlas, std::size_t region)
{
    setRegion(atlas, region);
}

//! @details The sprite is empty if the name is not found; SDL_GetError then gives "Unknown atlas region '<name>'".
//! @param	atlas		The atlas
//! @param	name		The name of the region
Sprite::Sprite(TextureAtlas const &atlas, std::string_view name)
{
    setRegion(atlas, name);
}

//! @param	texture		The texture
void Sprite::setTexture(Texture const &texture)
{
    texture_ = texture;
    source_.reset();
    origin_ = SDL_FPoint{0.0f, 0.0f};
}

//! @details On failure nothing changes and SDL_GetError gives the reason, "Invalid atlas region".
//! @param	atlas		The atlas
//! @param	region		The index of the region
//! @return	True on success
bool Sprite::setRegion(TextureAtlas const &atlas, std::size_t region)
{
    TextureAtlas::Region const *r = atlas.getRegion(region);
    if (!r)
    {
        SDL_SetError("Invalid atlas region");
        return false;
    }
    setSource(atlas.getTexture(), r->rect, r->origin);
    return true;
}

//! @details On failure nothing changes and SDL_GetError gives the reason, "Unknown atlas region '<name>'".
//! @param	atlas		The atlas
//! @param	name		The name of the region
//! @return	True on success
bool Sprite::setRegion(TextureAtlas const &atlas, std::string_view name)
{
    TextureAtlas::Region const *r = atlas.getRegion(name);
    if (!r)
    {
        SDL_SetError("Unknown atlas region '%.*s'", static_cast<int>(name.size()), name.data());
        return false;
    }
    setSource(atlas.getTexture(), r->rect, r->origin);
    return true;
}

//! @param	texture		The texture
//! @param	rect		The source rectangle, in texture pixels
//! @param	origin		The pivot, in pixels relative to the top-left corner of the rectangle
void Sprite::setSource(Texture const &texture, SDL_FRect const &rect, SDL_FPoint origin)
{
    texture_ = texture;
    source_ = rect;
    origin_ = origin;
}

//! @return	The texture, which is empty for an empty sprite
Texture const &Sprite::getTexture() const noexcept
{
    return texture_;
}

//! @return	The source rectangle, or std::nullopt for the whole texture
std::optional<SDL_FRect> Sprite::getSourceRect() const noexcept
{
    return source_;
}

//! @param	x		The x position
//! @param	y		The y position
void Sprite::setPosition(float x, float y) noexcept
{
    position_ = SDL_FPoint{x, y};
}

//! @return	The position of the pivot
SDL_FPoint Sprite::getPosition() const noexcept
{
    return position_;
}

//! @details It stays until the next region change.
//! @param	x		The x of the pivot
//! @param	y		The y of the pivot
void Sprite::setOrigin(float x, float y) noexcept
{
    origin_ = SDL_FPoint{x, y};
}

//! @return	The pivot
SDL_FPoint Sprite::getOrigin() const noexcept
{
    return origin_;
}

//! @details Fails, leaving the scale unchanged and setting no SDL error, unless both values are finite and greater
//! than 0.
//! @param	x		The horizontal scale
//! @param	y		The vertical scale
//! @return	True on success
bool Sprite::setScale(float x, float y) noexcept
{
    if (!std::isfinite(x) || !std::isfinite(y) || !(x > 0.0f) || !(y > 0.0f))
    {
        return false;
    }
    scale_ = SDL_FPoint{x, y};
    return true;
}

//! @return	The scale, which is {1, 1} by default
SDL_FPoint Sprite::getScale() const noexcept
{
    return scale_;
}

//! @param	degrees		The angle, in degrees
void Sprite::setRotation(double degrees) noexcept
{
    rotation_ = degrees;
}

//! @return	The rotation, in degrees
double Sprite::getRotation() const noexcept
{
    return rotation_;
}

//! @param	flip		The flip mode
void Sprite::setFlip(SDL_FlipMode flip) noexcept
{
    flip_ = flip;
}

//! @return	The flip, which is SDL_FLIP_NONE by default
SDL_FlipMode Sprite::getFlip() const noexcept
{
    return flip_;
}

//! @details The values are stored as given, and SDL clamps them when rendering.
//! @param	r		The red mod
//! @param	g		The green mod
//! @param	b		The blue mod
void Sprite::setColorMod(float r, float g, float b) noexcept
{
    color_.r = r;
    color_.g = g;
    color_.b = b;
}

//! @details The value is stored as given, and SDL clamps it when rendering.
//! @param	alpha		The alpha mod
void Sprite::setAlphaMod(float alpha) noexcept
{
    color_.a = alpha;
}

//! @return	The color mod, which is {1, 1, 1, 1} by default
SDL_FColor Sprite::getColorMod() const noexcept
{
    return color_;
}

//! @details Fails, drawing nothing, if the renderer is empty ("Parameter 'renderer' is invalid"), if the texture is
//! empty or dead ("Parameter 'texture' is invalid"), or if the texture was not created with this renderer ("Texture
//! was not created with this renderer"); SDL_GetError gives the reason. For the draw it sets the sprite's color and
//! alpha mod on the texture (wraps SDL_SetTextureColorModFloat and SDL_SetTextureAlphaModFloat), and afterwards it
//! restores the texture's previous mod.
//! @param	renderer	The renderer
//! @return	True on success
bool Sprite::draw(Renderer &renderer) const
{
    if (!renderer.get())
    {
        return SDL_InvalidParamError("renderer");
    }
    if (!texture_.get())
    {
        return SDL_InvalidParamError("texture");
    }
    if (SDL_GetRendererFromTexture(texture_.get()) != renderer.get())
    {
        return SDL_SetError("Texture was not created with this renderer");
    }
    SDL_FRect src{0.0f, 0.0f, 0.0f, 0.0f};
    if (source_)
    {
        src = *source_;
    }
    else if (!texture_.getSize(src.w, src.h))
    {
        return false;
    }
    float const ox = (flip_ & SDL_FLIP_HORIZONTAL) ? src.w - origin_.x : origin_.x;
    float const oy = (flip_ & SDL_FLIP_VERTICAL) ? src.h - origin_.y : origin_.y;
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
    : mode_(mode)
    , frames_(frames)
    , duration_(0.0)
    , cycle_(0.0)
    , texture_(atlas.getTexture())
{
    regions_.reserve(frames_.size());
    starts_.reserve(frames_.size());
    for (Frame const &frame : frames_)
    {
        regions_.push_back(*atlas.getRegion(frame.region));
        starts_.push_back(duration_);
        duration_ += frame.duration;
    }
    cycle_ = duration_;
    if (mode_ == Mode::PING_PONG && frames_.size() >= 2)
    {
        cycle_ = 2.0 * duration_ - frames_.front().duration - frames_.back().duration;
    }
}

//! @details Returns nullptr, and SDL_GetError gives the reason, if there are no frames ("Animation has no frames"), a
//! region index is invalid ("Invalid atlas region") or a duration is negative or not finite ("Invalid frame
//! duration").
//! @param	atlas		The atlas holding the regions
//! @param	frames		The frames
//! @param	mode		The mode
//! @return	The animation, or nullptr on failure
std::shared_ptr<SpriteAnimation const> SpriteAnimation::create(TextureAtlas const &atlas,
                                                               std::vector<Frame> const &frames, Mode mode)
{
    if (frames.empty())
    {
        SDL_SetError("Animation has no frames");
        return nullptr;
    }
    for (Frame const &frame : frames)
    {
        if (frame.region >= atlas.getRegionCount())
        {
            SDL_SetError("Invalid atlas region");
            return nullptr;
        }
        if (!std::isfinite(frame.duration) || frame.duration < 0.0)
        {
            SDL_SetError("Invalid frame duration");
            return nullptr;
        }
    }
    return std::shared_ptr<SpriteAnimation const>(new SpriteAnimation(atlas, frames, mode));
}

//! @return	The mode
SpriteAnimation::Mode SpriteAnimation::getMode() const noexcept
{
    return mode_;
}

//! @return	The frames
std::vector<SpriteAnimation::Frame> const &SpriteAnimation::getFrames() const noexcept
{
    return frames_;
}

//! @return	The number of frames
std::size_t SpriteAnimation::getFrameCount() const noexcept
{
    return frames_.size();
}

//! @param	index		The index of the frame, which must be less than the frame count
//! @return	The region of the frame
TextureAtlas::Region const &SpriteAnimation::getFrameRegion(std::size_t index) const
{
    assert(index < regions_.size());
    return regions_[index];
}

//! @return	The texture
Texture const &SpriteAnimation::getTexture() const noexcept
{
    return texture_;
}

//! @return	The duration of one forward pass, in seconds
double SpriteAnimation::getDuration() const noexcept
{
    return duration_;
}

//! @details It is the duration for LOOP and ONCE, and the forward and backward passes together for PING_PONG.
//! @return	The duration of one cycle, in seconds
double SpriteAnimation::getCycleDuration() const noexcept
{
    return cycle_;
}

//! @details A time that is negative or not a number counts as 0.
//! @param	time		The time in seconds
//! @return	The index of the frame in the frames of the animation
std::size_t SpriteAnimation::frameAt(double time) const noexcept
{
    std::size_t const n = frames_.size();
    double t = time;
    if (!(t > 0.0))
    {
        t = 0.0;
    }
    if (mode_ != Mode::ONCE && cycle_ > 0.0 && t > cycle_)
    {
        t = std::fmod(t, cycle_);
    }
    if (duration_ <= 0.0)
    {
        return mode_ == Mode::ONCE ? n - 1 : 0;
    }
    if (t < duration_)
    {
        return static_cast<std::size_t>(std::upper_bound(starts_.begin(), starts_.end(), t) - starts_.begin()) - 1;
    }
    if (mode_ == Mode::ONCE)
    {
        return n - 1;
    }
    if (mode_ == Mode::LOOP || n < 2)
    {
        return 0;
    }
    double const s = starts_[n - 1] - (t - duration_);
    auto const k = static_cast<std::size_t>(std::lower_bound(starts_.begin(), starts_.end(), s) - starts_.begin());
    return k == 0 ? 0 : k - 1;
}

//! @param	animation	The animation, or nullptr for none
AnimatedSprite::AnimatedSprite(std::shared_ptr<SpriteAnimation const> animation)
{
    setAnimation(std::move(animation));
}

//! @details A nullptr clears the animation and the texture.
//! @param	animation	The animation, or nullptr for none
void AnimatedSprite::setAnimation(std::shared_ptr<SpriteAnimation const> animation)
{
    animation_ = std::move(animation);
    time_ = 0.0;
    playing_ = true;
    if (!animation_)
    {
        frame_ = 0;
        setTexture(Texture{});
        return;
    }
    frame_ = animation_->frameAt(0.0);
    applyFrame();
}

//! @return	The animation, which is empty if there is none
std::shared_ptr<SpriteAnimation const> const &AnimatedSprite::getAnimation() const noexcept
{
    return animation_;
}

//! @details It does not rewind a finished ONCE animation.
void AnimatedSprite::play() noexcept
{
    playing_ = true;
}

void AnimatedSprite::pause() noexcept
{
    playing_ = false;
}

//! @return	True if advance moves the animation
bool AnimatedSprite::isPlaying() const noexcept
{
    return playing_;
}

void AnimatedSprite::restart()
{
    playing_ = true;
    if (animation_)
    {
        setTime(0.0);
    }
}

//! @details It does nothing if paused, without an animation, if the duration of the animation is 0, or if the time
//! is negative or not finite. The cost does not depend on the size of the step.
//! @param	seconds		The time to advance
void AnimatedSprite::advance(double seconds)
{
    if (!playing_ || !animation_ || !std::isfinite(seconds) || seconds < 0.0 || animation_->getDuration() <= 0.0)
    {
        return;
    }
    setTime(time_ + seconds);
}

//! @details It fails, changing nothing and setting no SDL error, if there is no animation or the time is negative or
//! not finite.
//! @param	seconds		The time
//! @return	True on success
bool AnimatedSprite::seekTime(double seconds)
{
    if (!animation_ || !std::isfinite(seconds) || seconds < 0.0)
    {
        return false;
    }
    setTime(seconds);
    return true;
}

//! @details It fails, changing nothing and setting no SDL error, if there is no animation or the index is not less
//! than the frame count.
//! @param	index		The index of the frame
//! @return	True on success
bool AnimatedSprite::seekFrame(std::size_t index)
{
    if (!animation_ || index >= animation_->getFrameCount())
    {
        return false;
    }
    double start = 0.0;
    std::vector<SpriteAnimation::Frame> const &frames = animation_->getFrames();
    for (std::size_t i = 0; i < index; ++i)
    {
        start += frames[i].duration;
    }
    setTime(start);
    return true;
}

//! @return	The position within the cycle, in seconds
double AnimatedSprite::getTime() const noexcept
{
    return time_;
}

//! @return	The index of the current frame, or 0 without an animation
std::size_t AnimatedSprite::getFrameIndex() const noexcept
{
    return frame_;
}

//! @details It is false without an animation.
//! @return	True if the animation is ONCE and has reached its end
bool AnimatedSprite::isFinished() const noexcept
{
    return animation_ && animation_->getMode() == SpriteAnimation::Mode::ONCE && time_ >= animation_->getDuration();
}

// Copies the region of the current frame and the texture of the animation into the base Sprite.
void AnimatedSprite::applyFrame()
{
    TextureAtlas::Region const &region = animation_->getFrameRegion(frame_);
    setSource(animation_->getTexture(), region.rect, region.origin);
}

// Reduces the time to the cycle (fmod for LOOP and PING_PONG, a clamp to the duration for ONCE), so any step takes
// constant time, then applies the frame shown at that time if it changed.
void AnimatedSprite::setTime(double time)
{
    double const cycle = animation_->getCycleDuration();
    if (animation_->getMode() == SpriteAnimation::Mode::ONCE)
    {
        time_ = std::min(time, animation_->getDuration());
    }
    else
    {
        time_ = cycle > 0.0 ? std::fmod(time, cycle) : 0.0;
    }
    std::size_t const frame = animation_->frameAt(time_);
    if (frame != frame_)
    {
        frame_ = frame;
        applyFrame();
    }
}

} // namespace Sdlx
