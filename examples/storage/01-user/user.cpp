/*
 * This example creates a window and renderer, and waits for the user to click on the window. By default, the window
 * color is blue; When storage succeeds, the window turns green, if it fails the window turns red and the error message
 * is logged. Left clicking will save a game, all other clicks will load a game.
 *
 * The primary goal is to show how to handle save data without blocking the main thread, while also making sure to keep
 * the storage handle open for as little as possible; many platforms do not allow keeping user storage open for long
 * periods of time so you _must_ be sure to only have user storage open when you are absolutely 100% ready to interact
 * with the storage handle.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Storage.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <string>
#include <vector>

/* This is the list of steps that will occur as part of saving or loading a game */
enum SaveState
{
    SAVE_STATE_UNSTARTED,               /* blue */
    SAVE_STATE_PROCESSING_GAME_WORLD,   /* yellow */
    SAVE_STATE_PREPARING_STORAGE,       /* cyan */
    SAVE_STATE_PROCESSING_STORAGE_FILE, /* magenta */
    SAVE_STATE_FINAL_CHECK              /* green if success, red if failed */
};

constexpr char const *SAVE_FILE_NAME = "save.sav";

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. */
class UserApp : public Sdlx::Application
{
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override
    {
        Sdlx::Session::setAppMetadata("User Storage Example", "1.0", "com.example.storage-user");

        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/storage/user", 640, 480, 0, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* initialize the default save state */
        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_UNSTARTED);
        storageReady_ = SDL_CreateSemaphore(0);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override
    {
        if (event.type() == SDL_EVENT_QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        } else if (event.type() == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (saveThread_) {
                SDL_Log("Ignoring interaction, save/load is in progress");
            } else {
                /* once the thread starts, it will update this to the first "real" state */
                SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_UNSTARTED);
                if (event->button.button == 1) {
                    saveThread_ =
                        SDL_CreateThread([](void *app) { return static_cast<UserApp *>(app)->writeSaveData(); },
                                         "Save Write Thread", this);
                } else {
                    saveThread_ =
                        SDL_CreateThread([](void *app) { return static_cast<UserApp *>(app)->readSaveData(); },
                                         "Save Read Thread", this);
                }
            }
        }
        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override
    {
        float red, green, blue;
        int const saveState = SDL_GetAtomicInt(&currentSaveState_);

        /* the main thread does not have to do much other than help the thread wait for storage to be ready and read
         * the result when the thread is finished
         */
        if (saveState == SAVE_STATE_PREPARING_STORAGE) {
            if (saveStorage_.isReady()) {
                SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_PROCESSING_STORAGE_FILE);
                SDL_SignalSemaphore(storageReady_);
            }
        } else if (saveState == SAVE_STATE_FINAL_CHECK) {
            if (saveThread_) {
                SDL_WaitThread(saveThread_, &saveResult_);
                saveThread_ = nullptr;
                if (saveResult_ == 0) {
                    SDL_Log("Save/Load complete!");
                } else {
                    SDL_Log("Save/Load failed: %s", SDL_GetError());
                }
            }
        }

        /* set the draw color based on the state of the save system */
        switch (saveState) {
            case SAVE_STATE_UNSTARTED:
                red = 0.0f;
                green = 0.0f;
                blue = 1.0f;
                break;
            case SAVE_STATE_PROCESSING_GAME_WORLD:
                red = 1.0f;
                green = 1.0f;
                blue = 0.0f;
                break;
            case SAVE_STATE_PREPARING_STORAGE:
                red = 0.0f;
                green = 1.0f;
                blue = 1.0f;
                break;
            case SAVE_STATE_PROCESSING_STORAGE_FILE:
                red = 1.0f;
                green = 0.0f;
                blue = 1.0f;
                break;
            case SAVE_STATE_FINAL_CHECK:
                if (saveResult_ == 0) {
                    red = 0.0f;
                    green = 1.0f;
                } else {
                    red = 1.0f;
                    green = 0.0f;
                }
                blue = 0.0f;
                break;
            default:
                red = 0.0f;
                green = 0.0f;
                blue = 0.0f;
                SDL_assert(!"Unrecognized save state");
                break;
        }
        renderer_.setDrawColorFloat(red, green, blue, SDL_ALPHA_OPAQUE_FLOAT); /* new color, full alpha. */

        /* clear the window to the draw color. */
        renderer_.clear();

        /* put the newly-cleared rendering on the screen. */
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once at shutdown, before the members are destroyed. */
    void quit(Result) override
    {
        /* If saving/loading is still in progress, force the thread not to wait */
        SDL_SignalSemaphore(storageReady_);
        SDL_WaitThread(saveThread_, nullptr);
        SDL_DestroySemaphore(storageReady_);
    }

  private:
    /* This function pretends to serialize a fictional game world, then starts opening the filesystem to write the
     * serialized data
     */
    int writeSaveData()
    {
        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_PROCESSING_GAME_WORLD);

        /* to keep things simple, let's just pretend that an entire game fits in 64-bits */
        Uint64 gameWorld = SDL_GetPerformanceCounter();

        /* now that save data is ready to go, we can start opening the filesystem */
        saveStorage_ = Sdlx::Storage::openUser("libsdl", "User Storage Example");
        if (!saveStorage_) {
            SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_FINAL_CHECK);
            return -1;
        }
        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_PREPARING_STORAGE);

        /* the main thread will eventually signal to us that storage is ready */
        SDL_WaitSemaphore(storageReady_);

        /* the save data can now be written to the storage device */
        bool const writeResult = saveStorage_.writeFile(SAVE_FILE_NAME, &gameWorld, sizeof(gameWorld));

        /* regardless of what happened above, we've reached the end of the routine */
        saveStorage_.close();
        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_FINAL_CHECK);

        return writeResult ? 0 : -1;
    }

    /* This function opens the filesystem to read a save file, then deserializes the data into fictional game world
     * data
     */
    int readSaveData()
    {
        Uint64 gameWorld = 0; /* to keep things simple, let's just pretend that an entire game fits in 64-bits */
        Uint64 saveLen = 0;

        /* start by preparing the filesystem for reading */
        saveStorage_ = Sdlx::Storage::openUser("libsdl", "User Storage Example");
        if (!saveStorage_) {
            SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_FINAL_CHECK);
            return -1;
        }
        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_PREPARING_STORAGE);

        /* the main thread will eventually signal to us that storage is ready */
        SDL_WaitSemaphore(storageReady_);

        if (!saveStorage_.getFileSize(SAVE_FILE_NAME, &saveLen)) {
            saveStorage_.close();
            SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_FINAL_CHECK);
            SDL_Log("Save data was not found");
            return -1;
        } else if (saveLen != sizeof(gameWorld)) {
            saveStorage_.close();
            SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_FINAL_CHECK);
            SDL_Log("Save data size is incorrect, was the file corrupted?");
            return -1;
        }

        /* once we've read the file in, the storage handle is no longer needed */
        bool const readResult = saveStorage_.readFile(SAVE_FILE_NAME, &gameWorld, sizeof(gameWorld));
        saveStorage_.close();

        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_PROCESSING_GAME_WORLD);

        if (readResult) {
            /* again, let's just pretend that an entire game fits in 64-bits */
            SDL_Log("Game World loaded, value was %" SDL_PRIu64, gameWorld);
        }

        /* regardless of what happened above, we've reached the end of the routine */
        SDL_SetAtomicInt(&currentSaveState_, SAVE_STATE_FINAL_CHECK);

        return readResult ? 0 : -1;
    }

    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;

    SDL_AtomicInt currentSaveState_{};

    /* During the final check, this indicates success or failure */
    int saveResult_ = -1;

    /* This is the thread that handles the majority of save operations */
    SDL_Thread *saveThread_ = nullptr;

    /* Opening storage is itself an async operation, so the thread will have some waiting to do */
    SDL_Semaphore *storageReady_ = nullptr;

    /* This is the handle for the user's filesystem. The Storage closes it when it is closed or destroyed. */
    Sdlx::Storage saveStorage_;
};

SDLX_APPLICATION_MAIN(UserApp)
