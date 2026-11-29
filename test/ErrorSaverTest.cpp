// Tests for ErrorSaver. These run headless: the error string needs no SDL session.

#include <Sdlx/ErrorSaver.h>

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <utility>

using Sdlx::ErrorSaver;

static_assert(!std::is_copy_constructible_v<ErrorSaver>, "ErrorSaver cannot be copied");
static_assert(std::is_nothrow_move_constructible_v<ErrorSaver>, "ErrorSaver must move without throwing");
static_assert(std::is_nothrow_default_constructible_v<ErrorSaver>, "ErrorSaver must be nothrow constructible");
static_assert(!std::is_convertible_v<ErrorSaver, bool>, "ErrorSaver must convert to bool only explicitly");

TEST(ErrorSaverTest, RestoresAfterScope)
{
    SDL_SetError("saved");
    {
        ErrorSaver saver;
        SDL_SetError("other");
        EXPECT_STREQ(SDL_GetError(), "other");
    }
    EXPECT_STREQ(SDL_GetError(), "saved");
}

TEST(ErrorSaverTest, SavedReturnsCopy)
{
    SDL_SetError("saved");
    ErrorSaver saver;
    SDL_SetError("other");
    EXPECT_TRUE(saver);
    EXPECT_EQ(saver.saved(), "saved");
}

TEST(ErrorSaverTest, ResetIsIdempotent)
{
    SDL_SetError("saved");
    ErrorSaver saver;
    SDL_SetError("other");
    saver.reset();
    EXPECT_FALSE(saver);
    EXPECT_STREQ(SDL_GetError(), "saved");
    SDL_SetError("later");
    saver.reset();
    EXPECT_STREQ(SDL_GetError(), "later");
}

TEST(ErrorSaverTest, ReleaseDoesNotRestore)
{
    SDL_SetError("saved");
    {
        ErrorSaver saver;
        SDL_SetError("other");
        saver.release();
        EXPECT_FALSE(saver);
    }
    EXPECT_STREQ(SDL_GetError(), "other");
}

TEST(ErrorSaverTest, RestoresEmptyError)
{
    SDL_ClearError();
    {
        ErrorSaver saver;
        SDL_SetError("other");
    }
    EXPECT_STREQ(SDL_GetError(), "");
}

TEST(ErrorSaverTest, MoveConstructorTransfers)
{
    SDL_SetError("saved");
    {
        ErrorSaver first;
        {
            ErrorSaver second(std::move(first));
            EXPECT_FALSE(first); // NOLINT(bugprone-use-after-move)
            EXPECT_TRUE(second);
            SDL_SetError("other");
            // The moved-from saver is inert: its destruction restores nothing
        }
        EXPECT_STREQ(SDL_GetError(), "saved");
        SDL_SetError("after");
    }
    EXPECT_STREQ(SDL_GetError(), "after");
}

TEST(ErrorSaverTest, MoveAssignmentRestoresTargetFirst)
{
    SDL_SetError("first");
    ErrorSaver target;
    SDL_SetError("second");
    ErrorSaver source;
    SDL_SetError("other");

    target = std::move(source);
    EXPECT_STREQ(SDL_GetError(), "first");
    EXPECT_FALSE(source); // NOLINT(bugprone-use-after-move)
    EXPECT_TRUE(target);
    EXPECT_EQ(target.saved(), "second");
    target.reset();
    EXPECT_STREQ(SDL_GetError(), "second");
}

TEST(ErrorSaverLifetime, RestoresAfterQuit)
{
    SDL_SetError("saved");
    {
        ErrorSaver saver;
        SDL_Quit();
        EXPECT_STREQ(SDL_GetError(), "");
    }
    EXPECT_STREQ(SDL_GetError(), "saved");
}
