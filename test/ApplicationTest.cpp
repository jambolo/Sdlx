// Tests Application through run<T>; runs headless with the dummy video driver, and every app stops at an iteration cap.

#include <Sdlx/Application.h>
#include <Sdlx/Event.h>
#include <Sdlx/Hints.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include "Lifetime.h"

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace kernel = Sdlx::detail;

static_assert(!std::is_copy_constructible_v<Sdlx::Application>);
static_assert(!std::is_copy_assignable_v<Sdlx::Application>);
static_assert(!std::is_move_constructible_v<Sdlx::Application>);
static_assert(std::is_abstract_v<Sdlx::Application>);
static_assert(std::has_virtual_destructor_v<Sdlx::Application>);

namespace
{
using Result = Sdlx::Application::Result;

struct Record
{
    std::vector<std::string> log;
    std::vector<std::string> args;
    int count = 0;
    bool capped = false;
    bool skipped = false;
    bool innerConstructed = false;
    int innerResult = -1;
    std::string innerError;
    Uint32 userType = 0;
    std::uint64_t session = 0;
    std::vector<std::uint64_t> sessions;
    SDL_WindowID windowId = 0;
    bool probeSession = false;
    bool probeWindowGone = false;
    int stepCount = 0;
    bool stepSession = false;
    bool aliveInInit = false;
    Uint32 initEvents = 1;
    Uint32 iterateEvents = 0;
    std::shared_ptr<kernel::ObjectState> block;
    std::weak_ptr<kernel::ObjectState> weak;
};

Record g_record;

class TestApp : public Sdlx::Application
{
  public:
    TestApp()
    {
        g_record.count = 0;
        g_record.log.push_back("construct");
    }

    ~TestApp() override { g_record.log.push_back("destroy"); }

    void quit(Result result) override
    {
        g_record.log.push_back(result == Result::SUCCESS ? "quit SUCCESS" : "quit FAILURE");
    }

    Result iterate() final
    {
        ++g_record.count;
        g_record.log.push_back("iterate");
        if (g_record.count > 1000)
        {
            g_record.capped = true;
            return Result::FAILURE;
        }
        return step(g_record.count);
    }

  protected:
    virtual Result step(int n) = 0;
};

class SuccessAt1 : public TestApp
{
  protected:
    Result step(int n) override { return n == 1 ? Result::SUCCESS : Result::CONTINUE; }
};

template <typename T> int runWith(int argc, char **argv)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    return Sdlx::Application::run<T>(argc, argv);
}

template <typename T> int runApp()
{
    char arg0[] = "ApplicationTest";
    char *argv[] = {arg0, nullptr};
    return runWith<T>(1, argv);
}

class ApplicationFixture : public ::testing::Test
{
  protected:
    void SetUp() override { g_record = Record{}; }

    void TearDown() override
    {
        Sdlx::Hints::reset(SDL_HINT_MAIN_CALLBACK_RATE);
        SDL_Quit();
    }
};

std::vector<std::string> filtered(std::vector<std::string> const &log, std::vector<std::string> const &keep)
{
    std::vector<std::string> out;
    for (auto const &entry : log)
    {
        for (auto const &k : keep)
        {
            if (entry == k)
            {
                out.push_back(entry);
                break;
            }
        }
    }
    return out;
}

// ApplicationTest apps

class ArgsApp : public TestApp
{
  public:
    Result init(std::vector<std::string> const &args) override
    {
        g_record.log.push_back("init");
        g_record.args = args;
        return Result::CONTINUE;
    }

  protected:
    Result step(int n) override { return n == 3 ? Result::SUCCESS : Result::CONTINUE; }
};

class FailureAt2 : public TestApp
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.log.push_back("init");
        return Result::CONTINUE;
    }

  protected:
    Result step(int n) override { return n == 2 ? Result::FAILURE : Result::CONTINUE; }
};

class InitFails : public TestApp
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.log.push_back("init");
        return Result::FAILURE;
    }

    Result event(Sdlx::Event const &) override
    {
        g_record.log.push_back("event");
        return Result::CONTINUE;
    }

  protected:
    Result step(int) override { return Result::CONTINUE; }
};

class InitSucceeds : public TestApp
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.log.push_back("init");
        return Result::SUCCESS;
    }

  protected:
    Result step(int) override { return Result::CONTINUE; }
};

class NoArgsApp : public TestApp
{
  public:
    Result init(std::vector<std::string> const &args) override
    {
        g_record.args = args;
        g_record.log.push_back("init");
        return Result::CONTINUE;
    }

  protected:
    Result step(int n) override { return n == 1 ? Result::SUCCESS : Result::CONTINUE; }
};

class UserEventApp : public TestApp
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.userType = SDL_RegisterEvents(1);
        return Result::CONTINUE;
    }

    Result event(Sdlx::Event const &e) override
    {
        if (g_record.userType != 0 && e.type() == g_record.userType)
        {
            g_record.log.push_back("user");
        }
        return Result::CONTINUE;
    }

  protected:
    Result step(int n) override
    {
        if (n == 1)
        {
            SDL_Event ev{};
            ev.type = g_record.userType;
            SDL_PushEvent(&ev);
            return Result::CONTINUE;
        }
        return n == 2 ? Result::SUCCESS : Result::CONTINUE;
    }
};

class QuitEventApp : public TestApp
{
  protected:
    Result step(int n) override
    {
        if (n == 1)
        {
            SDL_Event ev{};
            ev.type = static_cast<Uint32>(SDL_EVENT_QUIT);
            SDL_PushEvent(&ev);
        }
        return Result::CONTINUE;
    }
};

class InnerApp : public SuccessAt1
{
  public:
    InnerApp() { g_record.innerConstructed = true; }
};

class NestingApp : public TestApp
{
  protected:
    Result step(int n) override
    {
        if (n == 1)
        {
            char arg0[] = "ApplicationTest";
            char *argv[] = {arg0, nullptr};
            g_record.innerResult = Sdlx::Application::run<InnerApp>(1, argv);
            g_record.innerError = SDL_GetError();
            return Result::SUCCESS;
        }
        return Result::CONTINUE;
    }
};

class IdleApp : public TestApp
{
  protected:
    Result step(int) override { return Result::CONTINUE; }
};

std::unique_ptr<Sdlx::Application> nullFactory()
{
    return nullptr;
}

// ApplicationLifetime apps

class Probe
{
  public:
    ~Probe()
    {
        g_record.probeSession = kernel::isCurrentSession(g_record.session);
        g_record.probeWindowGone = SDL_GetWindowFromID(g_record.windowId) == nullptr;
    }
};

class WindowApp : public TestApp
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.session = kernel::currentSession();
        window_ = Sdlx::Window("ApplicationTest", 64, 64, SDL_WINDOW_HIDDEN);
        if (!window_)
        {
            g_record.skipped = true;
            return Result::SUCCESS;
        }
        g_record.windowId = SDL_GetWindowID(window_.get());
        return Result::CONTINUE;
    }

  protected:
    Result step(int n) override { return n == 1 ? Result::SUCCESS : Result::CONTINUE; }

  private:
    Probe probe_;
    Sdlx::Window window_;
};

class PreDestroyApp : public SuccessAt1
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        auto const session = kernel::currentSession();
        g_record.block = kernel::getObjectState(SDL_CreateProperties());
        g_record.block->addPreDestroyStep(
            [session]()
            {
                ++g_record.stepCount;
                g_record.stepSession = kernel::isCurrentSession(session);
            });
        return Result::CONTINUE;
    }
};

class DeferredApp : public SuccessAt1
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        auto block = kernel::getObjectState(SDL_CreateProperties());
        g_record.weak = block;
        block.reset();
        g_record.aliveInInit = !g_record.weak.expired();
        return Result::CONTINUE;
    }
};

class SessionRecorder : public SuccessAt1
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.sessions.push_back(kernel::currentSession());
        return Result::CONTINUE;
    }
};

class SessionMemberApp : public SuccessAt1
{
  private:
    Sdlx::Session session_{};
};

class EventsApp : public TestApp
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        g_record.initEvents = SDL_WasInit(SDL_INIT_EVENTS);
        return Result::CONTINUE;
    }

  protected:
    Result step(int n) override
    {
        if (n == 1)
        {
            g_record.iterateEvents = SDL_WasInit(SDL_INIT_EVENTS);
            return Result::SUCCESS;
        }
        return Result::CONTINUE;
    }
};

class SuccessAt2 : public TestApp
{
  protected:
    Result step(int n) override { return n == 2 ? Result::SUCCESS : Result::CONTINUE; }
};
} // namespace

class ApplicationTest : public ApplicationFixture
{
};

class ApplicationLifetime : public ApplicationFixture
{
};

class ApplicationSdlBehavior : public ApplicationFixture
{
};

TEST_F(ApplicationTest, RunsUntilSuccess)
{
    char a0[] = "ApplicationTest";
    char a1[] = "alpha";
    char a2[] = "beta";
    char *argv[] = {a0, a1, a2, nullptr};
    EXPECT_EQ(runWith<ArgsApp>(3, argv), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.args, (std::vector<std::string>{"ApplicationTest", "alpha", "beta"}));
    EXPECT_EQ(g_record.log, (std::vector<std::string>{"construct", "init", "iterate", "iterate", "iterate",
                                                       "quit SUCCESS", "destroy"}));
}

TEST_F(ApplicationTest, RunsUntilFailure)
{
    EXPECT_EQ(runApp<FailureAt2>(), 1);
    EXPECT_FALSE(g_record.capped);
    auto const &log = g_record.log;
    ASSERT_GE(log.size(), 4u);
    EXPECT_EQ(std::vector<std::string>(log.end() - 4, log.end()),
              (std::vector<std::string>{"iterate", "iterate", "quit FAILURE", "destroy"}));
    EXPECT_EQ(filtered(log, {"destroy"}).size(), 1u);
}

TEST_F(ApplicationTest, InitFailureSkipsIterateAndEvent)
{
    EXPECT_EQ(runApp<InitFails>(), 1);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.log, (std::vector<std::string>{"construct", "init", "quit FAILURE", "destroy"}));
}

TEST_F(ApplicationTest, InitSuccessSkipsIterate)
{
    EXPECT_EQ(runApp<InitSucceeds>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.log, (std::vector<std::string>{"construct", "init", "quit SUCCESS", "destroy"}));
}

TEST_F(ApplicationTest, NoArguments)
{
    EXPECT_EQ(runWith<NoArgsApp>(0, nullptr), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_TRUE(g_record.args.empty());
}

TEST_F(ApplicationTest, UserEventArrivesBeforeNextIterate)
{
    EXPECT_EQ(runApp<UserEventApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_NE(g_record.userType, 0u);
    EXPECT_EQ(filtered(g_record.log, {"iterate", "user"}), (std::vector<std::string>{"iterate", "user", "iterate"}));
}

TEST_F(ApplicationTest, DefaultEventEndsOnQuit)
{
    EXPECT_EQ(runApp<QuitEventApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.count, 1);
    auto const &log = g_record.log;
    ASSERT_GE(log.size(), 2u);
    EXPECT_EQ(std::vector<std::string>(log.end() - 2, log.end()),
              (std::vector<std::string>{"quit SUCCESS", "destroy"}));
}

TEST_F(ApplicationTest, DefaultVirtuals)
{
    auto app = Sdlx::Application::create<IdleApp>();
    ASSERT_NE(app, nullptr);
    EXPECT_EQ(app->init({}), Result::CONTINUE);
    EXPECT_EQ(app->event(Sdlx::Event(static_cast<Uint32>(SDL_EVENT_QUIT))), Result::SUCCESS);
    EXPECT_EQ(app->event(Sdlx::Event(static_cast<Uint32>(SDL_EVENT_KEY_DOWN))), Result::CONTINUE);
    app->Sdlx::Application::quit(Result::SUCCESS);
}

TEST_F(ApplicationTest, NestedRunFails)
{
    EXPECT_EQ(runApp<NestingApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.innerResult, 1);
    EXPECT_EQ(g_record.innerError, "An Application is already running");
    EXPECT_FALSE(g_record.innerConstructed);
}

TEST_F(ApplicationTest, NullFactoryFails)
{
    char arg0[] = "ApplicationTest";
    char *argv[] = {arg0, nullptr};
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Application::run(1, argv, nullptr), 1);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'factory' is invalid");
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(ApplicationTest, FactoryFailureFails)
{
    char arg0[] = "ApplicationTest";
    char *argv[] = {arg0, nullptr};
    EXPECT_EQ(Sdlx::Application::run(1, argv, &nullFactory), 1);
    EXPECT_EQ(SDL_WasInit(0), 0u);
    EXPECT_EQ(runApp<SuccessAt1>(), 0);
    EXPECT_FALSE(g_record.capped);
}

TEST_F(ApplicationTest, EntryPointsRefuseNull)
{
    char arg0[] = "ApplicationTest";
    char *argv[] = {arg0, nullptr};
    SDL_Event ev{};
    EXPECT_EQ(Sdlx::Application::appIterate(nullptr), SDL_APP_FAILURE);
    EXPECT_EQ(Sdlx::Application::appEvent(nullptr, &ev), SDL_APP_FAILURE);
    {
        auto app = Sdlx::Application::create<IdleApp>();
        ASSERT_NE(app, nullptr);
        void *state = app.get();
        EXPECT_EQ(Sdlx::Application::appEvent(state, nullptr), SDL_APP_FAILURE);
    }
    void *slot = nullptr;
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Application::appInit(&slot, 1, argv, nullptr), SDL_APP_FAILURE);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'factory' is invalid");
    EXPECT_EQ(slot, nullptr);
    Sdlx::Application::appQuit(nullptr, SDL_APP_SUCCESS);
}

TEST_F(ApplicationTest, SetIterationRate)
{
    EXPECT_TRUE(Sdlx::Application::setIterationRate(60));
    EXPECT_EQ(Sdlx::Hints::get(SDL_HINT_MAIN_CALLBACK_RATE), "60");
    EXPECT_TRUE(Sdlx::Application::setIterationRate(59.94));
    EXPECT_EQ(Sdlx::Hints::get(SDL_HINT_MAIN_CALLBACK_RATE), "59.94");
    EXPECT_TRUE(Sdlx::Application::setIterationRate(0));
    EXPECT_EQ(Sdlx::Hints::get(SDL_HINT_MAIN_CALLBACK_RATE), "0");
}

TEST_F(ApplicationTest, SetIterationRateRefusesInvalid)
{
    ASSERT_TRUE(Sdlx::Application::setIterationRate(60));
    double const bad[] = {-1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()};
    for (double hertz : bad)
    {
        SDL_ClearError();
        EXPECT_FALSE(Sdlx::Application::setIterationRate(hertz));
        EXPECT_STREQ(SDL_GetError(), "Parameter 'hertz' is invalid");
        EXPECT_EQ(Sdlx::Hints::get(SDL_HINT_MAIN_CALLBACK_RATE), "60");
    }
}

TEST_F(ApplicationTest, SetIterateOnEvent)
{
    EXPECT_TRUE(Sdlx::Application::setIterateOnEvent());
    EXPECT_EQ(Sdlx::Hints::get(SDL_HINT_MAIN_CALLBACK_RATE), "waitevent");
}

TEST_F(ApplicationLifetime, MembersDestroyedBeforeSdlQuit)
{
    int const result = runApp<WindowApp>();
    EXPECT_FALSE(g_record.capped);
    if (g_record.skipped)
    {
        GTEST_SKIP() << "dummy video driver unavailable";
    }
    EXPECT_EQ(result, 0);
    EXPECT_TRUE(g_record.probeSession);
    EXPECT_TRUE(g_record.probeWindowGone);
}

TEST_F(ApplicationLifetime, PreDestroyStepRunsBeforeSdlQuit)
{
    EXPECT_EQ(runApp<PreDestroyApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.stepCount, 1);
    EXPECT_TRUE(g_record.stepSession);
    g_record.block.reset();
}

TEST_F(ApplicationLifetime, DeferredReleasesWhenRunReturns)
{
    EXPECT_EQ(runApp<DeferredApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_TRUE(g_record.aliveInInit);
    EXPECT_TRUE(g_record.weak.expired());
}

TEST_F(ApplicationLifetime, SecondRunGetsNewSession)
{
    EXPECT_EQ(runApp<SessionRecorder>(), 0);
    EXPECT_EQ(runApp<SessionRecorder>(), 0);
    EXPECT_FALSE(g_record.capped);
    ASSERT_EQ(g_record.sessions.size(), 2u);
    EXPECT_NE(g_record.sessions[0], 0u);
    EXPECT_NE(g_record.sessions[1], 0u);
    EXPECT_NE(g_record.sessions[0], g_record.sessions[1]);
}

TEST_F(ApplicationLifetime, SessionMemberStillReturns)
{
    EXPECT_EQ(runApp<SessionMemberApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(SDL_WasInit(0), 0u);
    EXPECT_EQ(runApp<SuccessAt1>(), 0);
    EXPECT_FALSE(g_record.capped);
}

TEST_F(ApplicationSdlBehavior, SecondSdlQuitIsHarmless)
{
    EXPECT_TRUE(SDL_Init(SDL_INIT_EVENTS));
    SDL_Quit();
    EXPECT_EQ(SDL_WasInit(0), 0u);
    SDL_Quit();
    EXPECT_EQ(SDL_WasInit(0), 0u);
    EXPECT_TRUE(SDL_Init(SDL_INIT_EVENTS));
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    SDL_Quit();
}

TEST_F(ApplicationSdlBehavior, EventsInitializedOnlyAfterInit)
{
    EXPECT_EQ(runApp<EventsApp>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(g_record.initEvents, 0u);
    EXPECT_NE(g_record.iterateEvents, 0u);
}

TEST_F(ApplicationSdlBehavior, SdlQuitAfterRun)
{
    EXPECT_EQ(runApp<SuccessAt2>(), 0);
    EXPECT_FALSE(g_record.capped);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}
