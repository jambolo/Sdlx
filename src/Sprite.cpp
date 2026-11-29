#include "Sprite.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>

namespace Sdlx
{

Sprite::Sprite(Texture const &texture)
{
    setTexture(texture);
}

Sprite::Sprite(TextureAtlas const &atlas, std::size_t region)
{
    setRegion(atlas, region);
}

Sprite::Sprite(TextureAtlas const &atlas, std::string_view name)
{
    setRegion(atlas, name);
}

void Sprite::setTexture(Texture const &texture)
{
    texture_ = texture;
    source_.reset();
    origin_ = SDL_FPoint{0.0f, 0.0f};
}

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

void Sprite::setSource(Texture const &texture, SDL_FRect const &rect, SDL_FPoint origin)
{
    texture_ = texture;
    source_ = rect;
    origin_ = origin;
}

Texture const &Sprite::getTexture() const noexcept
{
    return texture_;
}

std::optional<SDL_FRect> Sprite::getSourceRect() const noexcept
{
    return source_;
}

void Sprite::setPosition(float x, float y) noexcept
{
    position_ = SDL_FPoint{x, y};
}

SDL_FPoint Sprite::getPosition() const noexcept
{
    return position_;
}

void Sprite::setOrigin(float x, float y) noexcept
{
    origin_ = SDL_FPoint{x, y};
}

SDL_FPoint Sprite::getOrigin() const noexcept
{
    return origin_;
}

bool Sprite::setScale(float x, float y) noexcept
{
    if (!std::isfinite(x) || !std::isfinite(y) || !(x > 0.0f) || !(y > 0.0f))
    {
        return false;
    }
    scale_ = SDL_FPoint{x, y};
    return true;
}

SDL_FPoint Sprite::getScale() const noexcept
{
    return scale_;
}

void Sprite::setRotation(double degrees) noexcept
{
    rotation_ = degrees;
}

double Sprite::getRotation() const noexcept
{
    return rotation_;
}

void Sprite::setFlip(SDL_FlipMode flip) noexcept
{
    flip_ = flip;
}

SDL_FlipMode Sprite::getFlip() const noexcept
{
    return flip_;
}

void Sprite::setColorMod(float r, float g, float b) noexcept
{
    color_.r = r;
    color_.g = g;
    color_.b = b;
}

void Sprite::setAlphaMod(float alpha) noexcept
{
    color_.a = alpha;
}

SDL_FColor Sprite::getColorMod() const noexcept
{
    return color_;
}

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

SpriteAnimation::Mode SpriteAnimation::getMode() const noexcept
{
    return mode_;
}

std::vector<SpriteAnimation::Frame> const &SpriteAnimation::getFrames() const noexcept
{
    return frames_;
}

std::size_t SpriteAnimation::getFrameCount() const noexcept
{
    return frames_.size();
}

TextureAtlas::Region const &SpriteAnimation::getFrameRegion(std::size_t index) const
{
    assert(index < regions_.size());
    return regions_[index];
}

Texture const &SpriteAnimation::getTexture() const noexcept
{
    return texture_;
}

double SpriteAnimation::getDuration() const noexcept
{
    return duration_;
}

double SpriteAnimation::getCycleDuration() const noexcept
{
    return cycle_;
}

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

AnimatedSprite::AnimatedSprite(std::shared_ptr<SpriteAnimation const> animation)
{
    setAnimation(std::move(animation));
}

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

std::shared_ptr<SpriteAnimation const> const &AnimatedSprite::getAnimation() const noexcept
{
    return animation_;
}

void AnimatedSprite::play() noexcept
{
    playing_ = true;
}

void AnimatedSprite::pause() noexcept
{
    playing_ = false;
}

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

void AnimatedSprite::advance(double seconds)
{
    if (!playing_ || !animation_ || !std::isfinite(seconds) || seconds < 0.0 || animation_->getDuration() <= 0.0)
    {
        return;
    }
    setTime(time_ + seconds);
}

bool AnimatedSprite::seekTime(double seconds)
{
    if (!animation_ || !std::isfinite(seconds) || seconds < 0.0)
    {
        return false;
    }
    setTime(seconds);
    return true;
}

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

double AnimatedSprite::getTime() const noexcept
{
    return time_;
}

std::size_t AnimatedSprite::getFrameIndex() const noexcept
{
    return frame_;
}

bool AnimatedSprite::isFinished() const noexcept
{
    return animation_ && animation_->getMode() == SpriteAnimation::Mode::ONCE && time_ >= animation_->getDuration();
}

void AnimatedSprite::applyFrame()
{
    TextureAtlas::Region const &region = animation_->getFrameRegion(frame_);
    setSource(animation_->getTexture(), region.rect, region.origin);
}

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
