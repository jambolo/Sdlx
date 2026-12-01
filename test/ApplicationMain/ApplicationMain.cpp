// The SDLX_APPLICATION_MAIN route: SDL provides main, and the app counts 3 iterations and exits with code 0.

#include <Sdlx/ApplicationMain.h>

#include <string>
#include <vector>

namespace
{
//! An application that succeeds on its third iteration.
class CountingApp final : public Sdlx::Application
{
public:
    //! Selects the dummy video driver; no window is created.
    CountingApp()
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    }

    //! Fails if called twice or without arguments.
    Result init(std::vector<std::string> const &args) override
    {
        if (initCalled_ || args.empty())
        {
            return Result::FAILURE;
        }
        initCalled_ = true;
        return Result::CONTINUE;
    }

    //! Succeeds on the third iteration; fails if init was not called or past the cap.
    Result iterate() override
    {
        if (!initCalled_ || iterations_ >= MaxIterations)
        {
            return Result::FAILURE;
        }
        ++iterations_;
        return iterations_ == 3 ? Result::SUCCESS : Result::CONTINUE;
    }

private:
    //! The most iterations allowed before failing.
    static constexpr int MaxIterations = 1000;

    //! Whether init has been called.
    bool initCalled_ = false;

    //! The number of iterations so far.
    int iterations_ = 0;
};
} // namespace

SDLX_APPLICATION_MAIN(CountingApp)
