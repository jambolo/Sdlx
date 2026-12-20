// The keyboard: devices, focus, key state, modifiers, key and scancode names, and the screen keyboard.
#pragma once

#include "Enums.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

//! The keyboard.
//!
//! Keyboard lists the connected keyboards and reads the keyboard state: which keys are pressed, the modifier state
//! and the window that has keyboard focus. It converts between scancodes (physical key positions), keycodes (what the
//! keys mean in the current layout) and their names, and tells whether a screen keyboard is available or shown. Text
//! entry is started on a window with Window::TextInput.
//!
//! All members are static, and Keyboard can't be constructed. Lists and names are returned as copies. Functions
//! report failure with an empty string, false, SDLK_UNKNOWN or Keyboard::Scancode::UNKNOWN; call SDL_GetError for the
//! reason. An argument that is out of range, such as a scancode outside the valid range or a null name, makes the
//! function fail.
//!
//! @warning    Call these functions on the main thread.
//! @see SDL_keyboard.h
class Keyboard {
  public:
    //! A set of modifier keys.
    //!
    //! @see SDL_Keymod
    enum class Keymod : SDL_Keymod {
        //! No modifier key.
        NONE = SDL_KMOD_NONE,
        //! The left Shift key.
        LSHIFT = SDL_KMOD_LSHIFT,
        //! The right Shift key.
        RSHIFT = SDL_KMOD_RSHIFT,
        //! The Level 5 Shift key.
        LEVEL5 = SDL_KMOD_LEVEL5,
        //! The left Ctrl key.
        LCTRL = SDL_KMOD_LCTRL,
        //! The right Ctrl key.
        RCTRL = SDL_KMOD_RCTRL,
        //! The left Alt key.
        LALT = SDL_KMOD_LALT,
        //! The right Alt key.
        RALT = SDL_KMOD_RALT,
        //! The left GUI key (often the Windows key).
        LGUI = SDL_KMOD_LGUI,
        //! The right GUI key (often the Windows key).
        RGUI = SDL_KMOD_RGUI,
        //! The Num Lock key.
        NUM = SDL_KMOD_NUM,
        //! The Caps Lock key.
        CAPS = SDL_KMOD_CAPS,
        //! The AltGr key.
        MODE = SDL_KMOD_MODE,
        //! The Scroll Lock key.
        SCROLL = SDL_KMOD_SCROLL,
        //! Either Ctrl key.
        CTRL = SDL_KMOD_CTRL,
        //! Either Shift key.
        SHIFT = SDL_KMOD_SHIFT,
        //! Either Alt key.
        ALT = SDL_KMOD_ALT,
        //! Either GUI key.
        GUI = SDL_KMOD_GUI,
    };

    //! A physical key on a keyboard.
    //!
    //! @see SDL_Scancode
    enum class Scancode : std::underlying_type_t<SDL_Scancode> {
        //! An unknown key.
        UNKNOWN = SDL_SCANCODE_UNKNOWN,
        //! The a key.
        A = SDL_SCANCODE_A,
        //! The b key.
        B = SDL_SCANCODE_B,
        //! The c key.
        C = SDL_SCANCODE_C,
        //! The d key.
        D = SDL_SCANCODE_D,
        //! The e key.
        E = SDL_SCANCODE_E,
        //! The f key.
        F = SDL_SCANCODE_F,
        //! The g key.
        G = SDL_SCANCODE_G,
        //! The h key.
        H = SDL_SCANCODE_H,
        //! The i key.
        I = SDL_SCANCODE_I,
        //! The j key.
        J = SDL_SCANCODE_J,
        //! The k key.
        K = SDL_SCANCODE_K,
        //! The l key.
        L = SDL_SCANCODE_L,
        //! The m key.
        M = SDL_SCANCODE_M,
        //! The n key.
        N = SDL_SCANCODE_N,
        //! The o key.
        O = SDL_SCANCODE_O,
        //! The p key.
        P = SDL_SCANCODE_P,
        //! The q key.
        Q = SDL_SCANCODE_Q,
        //! The r key.
        R = SDL_SCANCODE_R,
        //! The s key.
        S = SDL_SCANCODE_S,
        //! The t key.
        T = SDL_SCANCODE_T,
        //! The u key.
        U = SDL_SCANCODE_U,
        //! The v key.
        V = SDL_SCANCODE_V,
        //! The w key.
        W = SDL_SCANCODE_W,
        //! The x key.
        X = SDL_SCANCODE_X,
        //! The y key.
        Y = SDL_SCANCODE_Y,
        //! The z key.
        Z = SDL_SCANCODE_Z,
        //! The 1 key.
        N1 = SDL_SCANCODE_1,
        //! The 2 key.
        N2 = SDL_SCANCODE_2,
        //! The 3 key.
        N3 = SDL_SCANCODE_3,
        //! The 4 key.
        N4 = SDL_SCANCODE_4,
        //! The 5 key.
        N5 = SDL_SCANCODE_5,
        //! The 6 key.
        N6 = SDL_SCANCODE_6,
        //! The 7 key.
        N7 = SDL_SCANCODE_7,
        //! The 8 key.
        N8 = SDL_SCANCODE_8,
        //! The 9 key.
        N9 = SDL_SCANCODE_9,
        //! The 0 key.
        N0 = SDL_SCANCODE_0,
        //! The return key.
        RETURN = SDL_SCANCODE_RETURN,
        //! The escape key.
        ESCAPE = SDL_SCANCODE_ESCAPE,
        //! The backspace key.
        BACKSPACE = SDL_SCANCODE_BACKSPACE,
        //! The tab key.
        TAB = SDL_SCANCODE_TAB,
        //! The space key.
        SPACE = SDL_SCANCODE_SPACE,
        //! The minus key.
        MINUS = SDL_SCANCODE_MINUS,
        //! The equals key.
        EQUALS = SDL_SCANCODE_EQUALS,
        //! The left bracket key.
        LEFT_BRACKET = SDL_SCANCODE_LEFTBRACKET,
        //! The right bracket key.
        RIGHT_BRACKET = SDL_SCANCODE_RIGHTBRACKET,
        //! The backslash key.
        BACKSLASH = SDL_SCANCODE_BACKSLASH,
        //! The non-US hash key.
        NON_US_HASH = SDL_SCANCODE_NONUSHASH,
        //! The semicolon key.
        SEMICOLON = SDL_SCANCODE_SEMICOLON,
        //! The apostrophe key.
        APOSTROPHE = SDL_SCANCODE_APOSTROPHE,
        //! The grave key.
        GRAVE = SDL_SCANCODE_GRAVE,
        //! The comma key.
        COMMA = SDL_SCANCODE_COMMA,
        //! The period key.
        PERIOD = SDL_SCANCODE_PERIOD,
        //! The slash key.
        SLASH = SDL_SCANCODE_SLASH,
        //! The Caps Lock key.
        CAPS_LOCK = SDL_SCANCODE_CAPSLOCK,
        //! The f1 key.
        F1 = SDL_SCANCODE_F1,
        //! The f2 key.
        F2 = SDL_SCANCODE_F2,
        //! The f3 key.
        F3 = SDL_SCANCODE_F3,
        //! The f4 key.
        F4 = SDL_SCANCODE_F4,
        //! The f5 key.
        F5 = SDL_SCANCODE_F5,
        //! The f6 key.
        F6 = SDL_SCANCODE_F6,
        //! The f7 key.
        F7 = SDL_SCANCODE_F7,
        //! The f8 key.
        F8 = SDL_SCANCODE_F8,
        //! The f9 key.
        F9 = SDL_SCANCODE_F9,
        //! The f10 key.
        F10 = SDL_SCANCODE_F10,
        //! The f11 key.
        F11 = SDL_SCANCODE_F11,
        //! The f12 key.
        F12 = SDL_SCANCODE_F12,
        //! The Print Screen key.
        PRINT_SCREEN = SDL_SCANCODE_PRINTSCREEN,
        //! The Scroll Lock key.
        SCROLL_LOCK = SDL_SCANCODE_SCROLLLOCK,
        //! The pause key.
        PAUSE = SDL_SCANCODE_PAUSE,
        //! The insert key.
        INSERT = SDL_SCANCODE_INSERT,
        //! The home key.
        HOME = SDL_SCANCODE_HOME,
        //! The Page Up key.
        PAGE_UP = SDL_SCANCODE_PAGEUP,
        //! The delete key.
        DELETE_KEY = SDL_SCANCODE_DELETE,
        //! The end key.
        END = SDL_SCANCODE_END,
        //! The Page Down key.
        PAGE_DOWN = SDL_SCANCODE_PAGEDOWN,
        //! The right key.
        RIGHT = SDL_SCANCODE_RIGHT,
        //! The left key.
        LEFT = SDL_SCANCODE_LEFT,
        //! The down key.
        DOWN = SDL_SCANCODE_DOWN,
        //! The up key.
        UP = SDL_SCANCODE_UP,
        //! The Num Lock key (Clear on a Mac keyboard).
        NUM_LOCK_CLEAR = SDL_SCANCODE_NUMLOCKCLEAR,
        //! The keypad divide key.
        KP_DIVIDE = SDL_SCANCODE_KP_DIVIDE,
        //! The keypad multiply key.
        KP_MULTIPLY = SDL_SCANCODE_KP_MULTIPLY,
        //! The keypad minus key.
        KP_MINUS = SDL_SCANCODE_KP_MINUS,
        //! The keypad plus key.
        KP_PLUS = SDL_SCANCODE_KP_PLUS,
        //! The keypad enter key.
        KP_ENTER = SDL_SCANCODE_KP_ENTER,
        //! The keypad 1 key.
        KP_1 = SDL_SCANCODE_KP_1,
        //! The keypad 2 key.
        KP_2 = SDL_SCANCODE_KP_2,
        //! The keypad 3 key.
        KP_3 = SDL_SCANCODE_KP_3,
        //! The keypad 4 key.
        KP_4 = SDL_SCANCODE_KP_4,
        //! The keypad 5 key.
        KP_5 = SDL_SCANCODE_KP_5,
        //! The keypad 6 key.
        KP_6 = SDL_SCANCODE_KP_6,
        //! The keypad 7 key.
        KP_7 = SDL_SCANCODE_KP_7,
        //! The keypad 8 key.
        KP_8 = SDL_SCANCODE_KP_8,
        //! The keypad 9 key.
        KP_9 = SDL_SCANCODE_KP_9,
        //! The keypad 0 key.
        KP_0 = SDL_SCANCODE_KP_0,
        //! The keypad period key.
        KP_PERIOD = SDL_SCANCODE_KP_PERIOD,
        //! The non-US backslash key.
        NON_US_BACKSLASH = SDL_SCANCODE_NONUSBACKSLASH,
        //! The application key.
        APPLICATION = SDL_SCANCODE_APPLICATION,
        //! The power key.
        POWER = SDL_SCANCODE_POWER,
        //! The keypad equals key.
        KP_EQUALS = SDL_SCANCODE_KP_EQUALS,
        //! The f13 key.
        F13 = SDL_SCANCODE_F13,
        //! The f14 key.
        F14 = SDL_SCANCODE_F14,
        //! The f15 key.
        F15 = SDL_SCANCODE_F15,
        //! The f16 key.
        F16 = SDL_SCANCODE_F16,
        //! The f17 key.
        F17 = SDL_SCANCODE_F17,
        //! The f18 key.
        F18 = SDL_SCANCODE_F18,
        //! The f19 key.
        F19 = SDL_SCANCODE_F19,
        //! The f20 key.
        F20 = SDL_SCANCODE_F20,
        //! The f21 key.
        F21 = SDL_SCANCODE_F21,
        //! The f22 key.
        F22 = SDL_SCANCODE_F22,
        //! The f23 key.
        F23 = SDL_SCANCODE_F23,
        //! The f24 key.
        F24 = SDL_SCANCODE_F24,
        //! The execute key.
        EXECUTE = SDL_SCANCODE_EXECUTE,
        //! The help key.
        HELP = SDL_SCANCODE_HELP,
        //! The menu key.
        MENU = SDL_SCANCODE_MENU,
        //! The select key.
        SELECT = SDL_SCANCODE_SELECT,
        //! The stop key.
        STOP = SDL_SCANCODE_STOP,
        //! The again key.
        AGAIN = SDL_SCANCODE_AGAIN,
        //! The undo key.
        UNDO = SDL_SCANCODE_UNDO,
        //! The cut key.
        CUT = SDL_SCANCODE_CUT,
        //! The copy key.
        COPY = SDL_SCANCODE_COPY,
        //! The paste key.
        PASTE = SDL_SCANCODE_PASTE,
        //! The find key.
        FIND = SDL_SCANCODE_FIND,
        //! The mute key.
        MUTE = SDL_SCANCODE_MUTE,
        //! The volume up key.
        VOLUME_UP = SDL_SCANCODE_VOLUMEUP,
        //! The volume down key.
        VOLUME_DOWN = SDL_SCANCODE_VOLUMEDOWN,
        //! The keypad comma key.
        KP_COMMA = SDL_SCANCODE_KP_COMMA,
        //! The keypad equals key of an AS/400 keyboard.
        KP_EQUALS_AS400 = SDL_SCANCODE_KP_EQUALSAS400,
        //! The international 1 key.
        INTERNATIONAL_1 = SDL_SCANCODE_INTERNATIONAL1,
        //! The international 2 key.
        INTERNATIONAL_2 = SDL_SCANCODE_INTERNATIONAL2,
        //! The international 3 key.
        INTERNATIONAL_3 = SDL_SCANCODE_INTERNATIONAL3,
        //! The international 4 key.
        INTERNATIONAL_4 = SDL_SCANCODE_INTERNATIONAL4,
        //! The international 5 key.
        INTERNATIONAL_5 = SDL_SCANCODE_INTERNATIONAL5,
        //! The international 6 key.
        INTERNATIONAL_6 = SDL_SCANCODE_INTERNATIONAL6,
        //! The international 7 key.
        INTERNATIONAL_7 = SDL_SCANCODE_INTERNATIONAL7,
        //! The international 8 key.
        INTERNATIONAL_8 = SDL_SCANCODE_INTERNATIONAL8,
        //! The international 9 key.
        INTERNATIONAL_9 = SDL_SCANCODE_INTERNATIONAL9,
        //! The language 1 key.
        LANG_1 = SDL_SCANCODE_LANG1,
        //! The language 2 key.
        LANG_2 = SDL_SCANCODE_LANG2,
        //! The language 3 key.
        LANG_3 = SDL_SCANCODE_LANG3,
        //! The language 4 key.
        LANG_4 = SDL_SCANCODE_LANG4,
        //! The language 5 key.
        LANG_5 = SDL_SCANCODE_LANG5,
        //! The language 6 key.
        LANG_6 = SDL_SCANCODE_LANG6,
        //! The language 7 key.
        LANG_7 = SDL_SCANCODE_LANG7,
        //! The language 8 key.
        LANG_8 = SDL_SCANCODE_LANG8,
        //! The language 9 key.
        LANG_9 = SDL_SCANCODE_LANG9,
        //! The alternate erase key.
        ALT_ERASE = SDL_SCANCODE_ALTERASE,
        //! The SysRq key.
        SYS_REQ = SDL_SCANCODE_SYSREQ,
        //! The cancel key.
        CANCEL = SDL_SCANCODE_CANCEL,
        //! The clear key.
        CLEAR = SDL_SCANCODE_CLEAR,
        //! The prior key.
        PRIOR = SDL_SCANCODE_PRIOR,
        //! The second return key.
        RETURN_2 = SDL_SCANCODE_RETURN2,
        //! The separator key.
        SEPARATOR = SDL_SCANCODE_SEPARATOR,
        //! The out key.
        OUT_KEY = SDL_SCANCODE_OUT,
        //! The oper key.
        OPER = SDL_SCANCODE_OPER,
        //! The clear/again key.
        CLEAR_AGAIN = SDL_SCANCODE_CLEARAGAIN,
        //! The CrSel key.
        CR_SEL = SDL_SCANCODE_CRSEL,
        //! The ExSel key.
        EX_SEL = SDL_SCANCODE_EXSEL,
        //! The front key.
        FRONT = SDL_SCANCODE_FRONT,
        //! The keypad 00 key.
        KP_00 = SDL_SCANCODE_KP_00,
        //! The keypad 000 key.
        KP_000 = SDL_SCANCODE_KP_000,
        //! The thousands separator key.
        THOUSANDS_SEPARATOR = SDL_SCANCODE_THOUSANDSSEPARATOR,
        //! The decimal separator key.
        DECIMAL_SEPARATOR = SDL_SCANCODE_DECIMALSEPARATOR,
        //! The currency unit key.
        CURRENCY_UNIT = SDL_SCANCODE_CURRENCYUNIT,
        //! The currency subunit key.
        CURRENCY_SUBUNIT = SDL_SCANCODE_CURRENCYSUBUNIT,
        //! The keypad left parenthesis key.
        KP_LEFT_PAREN = SDL_SCANCODE_KP_LEFTPAREN,
        //! The keypad right parenthesis key.
        KP_RIGHT_PAREN = SDL_SCANCODE_KP_RIGHTPAREN,
        //! The keypad left brace key.
        KP_LEFT_BRACE = SDL_SCANCODE_KP_LEFTBRACE,
        //! The keypad right brace key.
        KP_RIGHT_BRACE = SDL_SCANCODE_KP_RIGHTBRACE,
        //! The keypad tab key.
        KP_TAB = SDL_SCANCODE_KP_TAB,
        //! The keypad backspace key.
        KP_BACKSPACE = SDL_SCANCODE_KP_BACKSPACE,
        //! The keypad a key.
        KP_A = SDL_SCANCODE_KP_A,
        //! The keypad b key.
        KP_B = SDL_SCANCODE_KP_B,
        //! The keypad c key.
        KP_C = SDL_SCANCODE_KP_C,
        //! The keypad d key.
        KP_D = SDL_SCANCODE_KP_D,
        //! The keypad e key.
        KP_E = SDL_SCANCODE_KP_E,
        //! The keypad f key.
        KP_F = SDL_SCANCODE_KP_F,
        //! The keypad xor key.
        KP_XOR = SDL_SCANCODE_KP_XOR,
        //! The keypad power key.
        KP_POWER = SDL_SCANCODE_KP_POWER,
        //! The keypad percent key.
        KP_PERCENT = SDL_SCANCODE_KP_PERCENT,
        //! The keypad less key.
        KP_LESS = SDL_SCANCODE_KP_LESS,
        //! The keypad greater key.
        KP_GREATER = SDL_SCANCODE_KP_GREATER,
        //! The keypad ampersand key.
        KP_AMPERSAND = SDL_SCANCODE_KP_AMPERSAND,
        //! The keypad double ampersand key.
        KP_DBL_AMPERSAND = SDL_SCANCODE_KP_DBLAMPERSAND,
        //! The keypad vertical bar key.
        KP_VERTICAL_BAR = SDL_SCANCODE_KP_VERTICALBAR,
        //! The keypad double vertical bar key.
        KP_DBL_VERTICAL_BAR = SDL_SCANCODE_KP_DBLVERTICALBAR,
        //! The keypad colon key.
        KP_COLON = SDL_SCANCODE_KP_COLON,
        //! The keypad hash key.
        KP_HASH = SDL_SCANCODE_KP_HASH,
        //! The keypad space key.
        KP_SPACE = SDL_SCANCODE_KP_SPACE,
        //! The keypad at key.
        KP_AT = SDL_SCANCODE_KP_AT,
        //! The keypad exclamation mark key.
        KP_EXCLAM = SDL_SCANCODE_KP_EXCLAM,
        //! The keypad memory store key.
        KP_MEM_STORE = SDL_SCANCODE_KP_MEMSTORE,
        //! The keypad memory recall key.
        KP_MEM_RECALL = SDL_SCANCODE_KP_MEMRECALL,
        //! The keypad memory clear key.
        KP_MEM_CLEAR = SDL_SCANCODE_KP_MEMCLEAR,
        //! The keypad memory add key.
        KP_MEM_ADD = SDL_SCANCODE_KP_MEMADD,
        //! The keypad memory subtract key.
        KP_MEM_SUBTRACT = SDL_SCANCODE_KP_MEMSUBTRACT,
        //! The keypad memory multiply key.
        KP_MEM_MULTIPLY = SDL_SCANCODE_KP_MEMMULTIPLY,
        //! The keypad memory divide key.
        KP_MEM_DIVIDE = SDL_SCANCODE_KP_MEMDIVIDE,
        //! The keypad plus/minus key.
        KP_PLUS_MINUS = SDL_SCANCODE_KP_PLUSMINUS,
        //! The keypad clear key.
        KP_CLEAR = SDL_SCANCODE_KP_CLEAR,
        //! The keypad clear entry key.
        KP_CLEAR_ENTRY = SDL_SCANCODE_KP_CLEARENTRY,
        //! The keypad binary key.
        KP_BINARY = SDL_SCANCODE_KP_BINARY,
        //! The keypad octal key.
        KP_OCTAL = SDL_SCANCODE_KP_OCTAL,
        //! The keypad decimal key.
        KP_DECIMAL = SDL_SCANCODE_KP_DECIMAL,
        //! The keypad hexadecimal key.
        KP_HEXADECIMAL = SDL_SCANCODE_KP_HEXADECIMAL,
        //! The left Ctrl key.
        LCTRL = SDL_SCANCODE_LCTRL,
        //! The left Shift key.
        LSHIFT = SDL_SCANCODE_LSHIFT,
        //! The left Alt key.
        LALT = SDL_SCANCODE_LALT,
        //! The left GUI key (often the Windows key).
        LGUI = SDL_SCANCODE_LGUI,
        //! The right Ctrl key.
        RCTRL = SDL_SCANCODE_RCTRL,
        //! The right Shift key.
        RSHIFT = SDL_SCANCODE_RSHIFT,
        //! The right Alt key.
        RALT = SDL_SCANCODE_RALT,
        //! The right GUI key (often the Windows key).
        RGUI = SDL_SCANCODE_RGUI,
        //! The mode key.
        MODE = SDL_SCANCODE_MODE,
        //! The sleep key.
        SLEEP = SDL_SCANCODE_SLEEP,
        //! The wake key.
        WAKE = SDL_SCANCODE_WAKE,
        //! The channel increment key.
        CHANNEL_INCREMENT = SDL_SCANCODE_CHANNEL_INCREMENT,
        //! The channel decrement key.
        CHANNEL_DECREMENT = SDL_SCANCODE_CHANNEL_DECREMENT,
        //! The media play key.
        MEDIA_PLAY = SDL_SCANCODE_MEDIA_PLAY,
        //! The media pause key.
        MEDIA_PAUSE = SDL_SCANCODE_MEDIA_PAUSE,
        //! The media record key.
        MEDIA_RECORD = SDL_SCANCODE_MEDIA_RECORD,
        //! The media fast forward key.
        MEDIA_FAST_FORWARD = SDL_SCANCODE_MEDIA_FAST_FORWARD,
        //! The media rewind key.
        MEDIA_REWIND = SDL_SCANCODE_MEDIA_REWIND,
        //! The media next track key.
        MEDIA_NEXT_TRACK = SDL_SCANCODE_MEDIA_NEXT_TRACK,
        //! The media previous track key.
        MEDIA_PREVIOUS_TRACK = SDL_SCANCODE_MEDIA_PREVIOUS_TRACK,
        //! The media stop key.
        MEDIA_STOP = SDL_SCANCODE_MEDIA_STOP,
        //! The media eject key.
        MEDIA_EJECT = SDL_SCANCODE_MEDIA_EJECT,
        //! The media play/pause key.
        MEDIA_PLAY_PAUSE = SDL_SCANCODE_MEDIA_PLAY_PAUSE,
        //! The media select key.
        MEDIA_SELECT = SDL_SCANCODE_MEDIA_SELECT,
        //! The application control new key.
        AC_NEW = SDL_SCANCODE_AC_NEW,
        //! The application control open key.
        AC_OPEN = SDL_SCANCODE_AC_OPEN,
        //! The application control close key.
        AC_CLOSE = SDL_SCANCODE_AC_CLOSE,
        //! The application control exit key.
        AC_EXIT = SDL_SCANCODE_AC_EXIT,
        //! The application control save key.
        AC_SAVE = SDL_SCANCODE_AC_SAVE,
        //! The application control print key.
        AC_PRINT = SDL_SCANCODE_AC_PRINT,
        //! The application control properties key.
        AC_PROPERTIES = SDL_SCANCODE_AC_PROPERTIES,
        //! The application control search key.
        AC_SEARCH = SDL_SCANCODE_AC_SEARCH,
        //! The application control home key.
        AC_HOME = SDL_SCANCODE_AC_HOME,
        //! The application control back key.
        AC_BACK = SDL_SCANCODE_AC_BACK,
        //! The application control forward key.
        AC_FORWARD = SDL_SCANCODE_AC_FORWARD,
        //! The application control stop key.
        AC_STOP = SDL_SCANCODE_AC_STOP,
        //! The application control refresh key.
        AC_REFRESH = SDL_SCANCODE_AC_REFRESH,
        //! The application control bookmarks key.
        AC_BOOKMARKS = SDL_SCANCODE_AC_BOOKMARKS,
        //! The left soft key.
        SOFT_LEFT = SDL_SCANCODE_SOFTLEFT,
        //! The right soft key.
        SOFT_RIGHT = SDL_SCANCODE_SOFTRIGHT,
        //! The call key.
        CALL = SDL_SCANCODE_CALL,
        //! The end call key.
        END_CALL = SDL_SCANCODE_ENDCALL,
        //! The first of the codes reserved for dynamic keys.
        RESERVED = SDL_SCANCODE_RESERVED,
        //! The number of scancodes.
        COUNT = SDL_SCANCODE_COUNT,
    };

    Keyboard() = delete;

    //! Tests whether a keyboard is connected.
    //!
    //! The keyboards can be listed with getAll.
    //!
    //! @return true if a keyboard is connected.
    //! @see SDL_HasKeyboard
    static bool isConnected() noexcept { return SDL_HasKeyboard(); }

    //! Returns the IDs of the connected keyboards.
    //!
    //! @see SDL_GetKeyboards
    [[nodiscard]] static std::vector<SDL_KeyboardID> getAll() noexcept;

    //! Returns the name of a keyboard.
    //!
    //! @see SDL_GetKeyboardNameForID
    static std::string getName(SDL_KeyboardID id) noexcept;

    //! Returns the window that has keyboard focus.
    //!
    //! The Window does not own the window: it never destroys it, and it becomes empty when the window is destroyed.
    //!
    //! @return The window; empty if no window has keyboard focus.
    //! @see SDL_GetKeyboardFocus
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetKeyboardFocus()); }

    //! Returns the state of every key.
    //!
    //! The array has one entry per scancode, indexed by the value of a Keyboard::Scancode, which is true while the key
    //! is pressed. It is updated when events are pumped, so a key pressed and released between two pumps never shows as
    //! pressed; use key events to see every press. The array has Keyboard::Scancode::COUNT entries and stays valid for
    //! the whole process. Do not free it. To test one key, isPressed is simpler:
    //!
    //! @code{.cpp}
    //! bool const *keys = Keyboard::getState();
    //! bool const jump = keys[static_cast<int>(Keyboard::Scancode::SPACE)]; // or Keyboard::isPressed(...)
    //! @endcode
    //!
    //! @return The array.
    //! @see SDL_GetKeyboardState
    static bool const *getState() noexcept { return SDL_GetKeyboardState(nullptr); }

    //! Returns the state of every key, and the number of keys.
    //!
    //! The array is the one the other getState returns, with one entry per scancode, true while the key is pressed. It
    //! has Keyboard::Scancode::COUNT entries and stays valid for the whole process. Do not free it.
    //!
    //! @param numkeys Receives the number of entries
    //! @return The array.
    //! @see SDL_GetKeyboardState
    static bool const *getState(int &numkeys) noexcept { return SDL_GetKeyboardState(&numkeys); }

    //! Tests whether a key is pressed.
    //!
    //! @see SDL_GetKeyboardState
    static bool isPressed(Scancode scancode) noexcept;

    //! Releases every pressed key.
    //!
    //! A key-up event is sent for each key that was pressed.
    //!
    //! @see SDL_ResetKeyboard
    static void reset() noexcept { SDL_ResetKeyboard(); }

    //! Returns the modifier keys that are down.
    //!
    //! The state includes the lock keys (Caps Lock, Num Lock, Scroll Lock) that are on.
    //!
    //! @return The modifiers, as Keyboard::Keymod values combined with |.
    //! @see SDL_GetModState
    static Keymod getModState() noexcept { return static_cast<Keymod>(SDL_GetModState()); }

    //! Sets the modifier state that is reported.
    //!
    //! Only the modifier state changes; the state of the keys does not.
    //!
    //! @param modstate The modifiers, as Keyboard::Keymod values combined with |
    //! @see SDL_SetModState
    static void setModState(Keymod modstate) noexcept { SDL_SetModState(static_cast<SDL_Keymod>(modstate)); }

    //! Returns the keycode of a scancode in the current keyboard layout.
    //!
    //! The keycode is what the key at that position produces in the current layout while the given modifiers are held.
    //!
    //! @param scancode The scancode
    //! @param modstate The modifiers to apply
    //! @param keyEvent true for the keycode that a key event would report, which ignores the modifiers apart from the
    //!                 options in SDL_HINT_KEYCODE_OPTIONS
    //! @return The keycode, or SDLK_UNKNOWN on failure.
    //! @see SDL_GetKeyFromScancode
    static SDL_Keycode getKeyFromScancode(Scancode scancode, Keymod modstate, bool keyEvent) noexcept {
        return SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(scancode), static_cast<SDL_Keymod>(modstate), keyEvent);
    }

    //! Returns the scancode of a keycode in the current keyboard layout.
    //!
    //! If several keys produce the keycode, the first one found is returned.
    //!
    //! @param key The keycode
    //! @return The scancode, or Keyboard::Scancode::UNKNOWN on failure.
    //! @see SDL_GetScancodeFromKey
    static Scancode getScancodeFromKey(SDL_Keycode key) noexcept {
        return static_cast<Scancode>(SDL_GetScancodeFromKey(key, nullptr));
    }

    //! Returns the scancode of a keycode, and the modifiers needed to type it.
    //!
    //! The current keyboard layout is used. If several combinations of key and modifiers produce the keycode, the first
    //! one found is returned.
    //!
    //! @param key The keycode
    //! @param modstate Receives the modifiers needed
    //! @return The scancode, or Keyboard::Scancode::UNKNOWN on failure.
    //! @see SDL_GetScancodeFromKey
    static Scancode getScancodeFromKey(SDL_Keycode key, Keymod &modstate) noexcept {
        auto sdlModstate = static_cast<SDL_Keymod>(modstate);
        auto const scancode = static_cast<Scancode>(SDL_GetScancodeFromKey(key, &sdlModstate));
        modstate = static_cast<Keymod>(sdlModstate);
        return scancode;
    }

    //! Sets the name of a scancode.
    //!
    //! @see SDL_SetScancodeName
    static bool setScancodeName(Scancode scancode, char const *name) noexcept;

    //! Returns the name of a scancode.
    //!
    //! @see SDL_GetScancodeName
    static std::string getScancodeName(Scancode scancode) noexcept;

    //! Returns the scancode that has a name.
    //!
    //! @see SDL_GetScancodeFromName
    static Scancode getScancodeFromName(char const *name) noexcept;

    //! Returns the name of a keycode.
    //!
    //! @see SDL_GetKeyName
    static std::string getKeyName(SDL_Keycode key) noexcept;

    //! Returns the keycode that has a name.
    //!
    //! A name of one character names the key that produces that character. A longer name is compared, ignoring case,
    //! with the names that getKeyName returns, such as "Return".
    //!
    //! @param name The name
    //! @return The keycode, or SDLK_UNKNOWN if the name is not recognized.
    //! @see SDL_GetKeyFromName
    static SDL_Keycode getKeyFromName(char const *name) noexcept { return SDL_GetKeyFromName(name); }

    //! Tests whether the platform has a screen keyboard.
    //!
    //! On such a platform, starting text input on a window (see Window::TextInput) can show the screen keyboard.
    //!
    //! @return true if there is a screen keyboard; false on the dummy video driver.
    //! @see SDL_HasScreenKeyboardSupport
    static bool hasScreenKeyboardSupport() noexcept { return SDL_HasScreenKeyboardSupport(); }

    //! Tests whether the screen keyboard is shown for a window.
    //!
    //! On a platform that has a screen keyboard (see hasScreenKeyboardSupport), starting text input on the window can
    //! show it.
    //!
    //! @param window The window
    //! @return true if the screen keyboard is shown; false if it is not, or if the Window is empty.
    //! @see SDL_ScreenKeyboardShown
    static bool isScreenKeyboardShown(Window const &window) noexcept { return SDL_ScreenKeyboardShown(window.get()); }
};

//! Lets Keyboard::Keymod values be combined with the bitwise operators.
template <> struct IsBitmask<Keyboard::Keymod> : std::true_type {};

} // namespace Sdlx
