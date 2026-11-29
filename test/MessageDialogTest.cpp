// Tests MessageDialog; runs headless and never shows a message box.
#include <Sdlx/MessageDialog.h>

#include <gtest/gtest.h>

#include <string>
#include <type_traits>

using Sdlx::MessageDialog;
using Sdlx::Window;

static_assert(std::is_copy_constructible_v<MessageDialog>);
static_assert(std::is_copy_assignable_v<MessageDialog>);
static_assert(std::is_nothrow_move_constructible_v<MessageDialog>);

namespace
{

// Safety net: forces the dummy driver; returns true when the environment names a real driver (test must skip).
bool realDriverRequested()
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    char const *env = SDL_getenv("SDL_VIDEO_DRIVER");
    return env && SDL_strcmp(env, "dummy") != 0;
}

#define MESSAGE_DIALOG_SAFETY_NET()                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (realDriverRequested())                                                                                     \
        {                                                                                                              \
            GTEST_SKIP() << "SDL_VIDEO_DRIVER names a real driver";                                                    \
        }                                                                                                              \
    } while (false)

// Initializes the video subsystem with the dummy driver for each test
class MessageDialogWithVideoTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        MESSAGE_DIALOG_SAFETY_NET();
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << "Video is not available: " << SDL_GetError();
        }
        initialized_ = true;
    }

    void TearDown() override
    {
        if (initialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

  private:
    bool initialized_ = false;
};

TEST(MessageDialogTest, Defaults)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    MessageDialog dialog;
    EXPECT_EQ(dialog.getFlags(), 0u);
    EXPECT_TRUE(dialog.getTitle().empty());
    EXPECT_TRUE(dialog.getMessage().empty());
    EXPECT_TRUE(dialog.getButtons().empty());
    EXPECT_FALSE(dialog.getColorScheme().has_value());
    EXPECT_FALSE(dialog.hasParent());
    EXPECT_EQ(dialog.getParentID(), 0u);
}

TEST(MessageDialogTest, ThreeArgConstructor)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    MessageDialog dialog(SDL_MESSAGEBOX_WARNING, "title", "message");
    EXPECT_EQ(dialog.getFlags(), static_cast<SDL_MessageBoxFlags>(SDL_MESSAGEBOX_WARNING));
    EXPECT_EQ(dialog.getTitle(), "title");
    EXPECT_EQ(dialog.getMessage(), "message");
    EXPECT_TRUE(dialog.getButtons().empty());
}

TEST(MessageDialogTest, SettersStoreAndChain)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    MessageDialog dialog;
    SDL_MessageBoxColorScheme scheme{};
    scheme.colors[SDL_MESSAGEBOX_COLOR_TEXT].r = 7;
    MessageDialog &result =
        dialog.setFlags(SDL_MESSAGEBOX_ERROR).setTitle("t").setMessage("m").addButton(1, "one").setColorScheme(scheme);
    EXPECT_EQ(&result, &dialog);
    EXPECT_EQ(dialog.getFlags(), static_cast<SDL_MessageBoxFlags>(SDL_MESSAGEBOX_ERROR));
    EXPECT_EQ(dialog.getTitle(), "t");
    EXPECT_EQ(dialog.getMessage(), "m");
    ASSERT_EQ(dialog.getButtons().size(), 1u);
    ASSERT_TRUE(dialog.getColorScheme().has_value());
    EXPECT_EQ(dialog.getColorScheme()->colors[SDL_MESSAGEBOX_COLOR_TEXT].r, 7);
    EXPECT_EQ(&dialog.clearColorScheme(), &dialog);
    EXPECT_FALSE(dialog.getColorScheme().has_value());
    EXPECT_EQ(&dialog.clearButtons(), &dialog);
    EXPECT_TRUE(dialog.getButtons().empty());
}

TEST(MessageDialogTest, AddButtonKeepsOrderAndFields)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    MessageDialog dialog;
    dialog.addButton(5, "first", SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT)
        .addButton(-3, "second", SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT)
        .addButton(9, "third");
    auto const &buttons = dialog.getButtons();
    ASSERT_EQ(buttons.size(), 3u);
    EXPECT_EQ(buttons[0].id, 5);
    EXPECT_EQ(buttons[0].text, "first");
    EXPECT_EQ(buttons[0].flags, static_cast<SDL_MessageBoxButtonFlags>(SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT));
    EXPECT_EQ(buttons[1].id, -3);
    EXPECT_EQ(buttons[1].text, "second");
    EXPECT_EQ(buttons[1].flags, static_cast<SDL_MessageBoxButtonFlags>(SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT));
    EXPECT_EQ(buttons[2].id, 9);
    EXPECT_EQ(buttons[2].flags, 0u);
}

TEST(MessageDialogTest, CopyIsIndependent)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    MessageDialog original(0, "a", "b");
    original.addButton(1, "x");
    MessageDialog copy = original;
    copy.setTitle("changed").addButton(2, "y");
    EXPECT_EQ(original.getTitle(), "a");
    EXPECT_EQ(original.getButtons().size(), 1u);
    EXPECT_EQ(copy.getTitle(), "changed");
    EXPECT_EQ(copy.getButtons().size(), 2u);
}

TEST(MessageDialogTest, EmptyParentIsRecordedWithZeroID)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    MessageDialog dialog;
    dialog.setParent(Window());
    EXPECT_TRUE(dialog.hasParent());
    EXPECT_EQ(dialog.getParentID(), 0u);
    dialog.clearParent();
    EXPECT_FALSE(dialog.hasParent());
    EXPECT_EQ(dialog.getParentID(), 0u);
}

TEST(MessageDialogTest, ShowRefusesEmptyParent)
{
    MESSAGE_DIALOG_SAFETY_NET();
    MessageDialog dialog(SDL_MESSAGEBOX_INFORMATION, "title", "message");
    dialog.addButton(1, "ok").setParent(Window());
    SDL_ClearError();
    EXPECT_EQ(dialog.show(), std::nullopt);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
}

TEST(MessageDialogTest, ShowSimpleRefusesEmptyParent)
{
    MESSAGE_DIALOG_SAFETY_NET();
    SDL_ClearError();
    EXPECT_FALSE(MessageDialog::showSimple(SDL_MESSAGEBOX_ERROR, "t", "m", Window()));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
}

TEST_F(MessageDialogWithVideoTest, SetParentRecordsWindowID)
{
    Window window("t", 64, 64);
    ASSERT_TRUE(window) << SDL_GetError();
    MessageDialog dialog;
    dialog.setParent(window);
    EXPECT_TRUE(dialog.hasParent());
    EXPECT_NE(dialog.getParentID(), 0u);
    EXPECT_EQ(dialog.getParentID(), window.getID());
}

TEST_F(MessageDialogWithVideoTest, ShowRefusesDestroyedParent)
{
    Window window("t", 64, 64);
    ASSERT_TRUE(window) << SDL_GetError();
    MessageDialog dialog(SDL_MESSAGEBOX_INFORMATION, "title", "message");
    dialog.addButton(1, "ok").setParent(window);
    ASSERT_NE(dialog.getParentID(), 0u);
    window.reset();
    SDL_ClearError();
    EXPECT_EQ(dialog.show(), std::nullopt);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
}

} // namespace
