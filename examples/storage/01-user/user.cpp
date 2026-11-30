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

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <memory>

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

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;

    SDL_AtomicInt currentSaveState{};

    /* During the final check, this indicates success or failure */
    int saveResult = -1;

    /* This is the thread that handles the majority of save operations */
    SDL_Thread *saveThread = nullptr;

    /* Opening storage is itself an async operation, so the thread will have some waiting to do */
    SDL_Semaphore *storageReady = nullptr;

    /* This is the handle for the user's filesystem. Sdlx has no storage wrapper. */
    SDL_Storage *saveStorage = nullptr;
};

/* This function pretends to serialize a fictional game world, then starts opening the filesystem to write the
 * serialized data
 */
static int SDLCALL writeSaveData(void *data)
{
    auto &state = *static_cast<AppState *>(data);

    SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_PROCESSING_GAME_WORLD);

    /* to keep things simple, let's just pretend that an entire game fits in 64-bits */
    Uint64 gameWorld = SDL_GetPerformanceCounter();

    /* now that save data is ready to go, we can start opening the filesystem */
    state.saveStorage = SDL_OpenUserStorage("libsdl", "User Storage Example", 0);
    if (!state.saveStorage) {
        SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_FINAL_CHECK);
        return -1;
    }
    SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_PREPARING_STORAGE);

    /* the main thread will eventually signal to us that storage is ready */
    SDL_WaitSemaphore(state.storageReady);

    /* the save data can now be written to the storage device */
    bool const writeResult = SDL_WriteStorageFile(state.saveStorage, SAVE_FILE_NAME, &gameWorld, sizeof(gameWorld));

    /* regardless of what happened above, we've reached the end of the routine */
    SDL_CloseStorage(state.saveStorage);
    SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_FINAL_CHECK);

    return writeResult ? 0 : -1;
}

/* This function opens the filesystem to read a save file, then deserializes the data into fictional game world data
 */
static int SDLCALL readSaveData(void *data)
{
    auto &state = *static_cast<AppState *>(data);
    Uint64 gameWorld = 0; /* to keep things simple, let's just pretend that an entire game fits in 64-bits */
    Uint64 saveLen = 0;

    /* start by preparing the filesystem for reading */
    state.saveStorage = SDL_OpenUserStorage("libsdl", "User Storage Example", 0);
    if (!state.saveStorage) {
        SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_FINAL_CHECK);
        return -1;
    }
    SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_PREPARING_STORAGE);

    /* the main thread will eventually signal to us that storage is ready */
    SDL_WaitSemaphore(state.storageReady);

    if (!SDL_GetStorageFileSize(state.saveStorage, SAVE_FILE_NAME, &saveLen)) {
        SDL_CloseStorage(state.saveStorage);
        SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_FINAL_CHECK);
        SDL_Log("Save data was not found");
        return -1;
    } else if (saveLen != sizeof(gameWorld)) {
        SDL_CloseStorage(state.saveStorage);
        SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_FINAL_CHECK);
        SDL_Log("Save data size is incorrect, was the file corrupted?");
        return -1;
    }

    /* once we've read the file in, the storage handle is no longer needed */
    bool const readResult = SDL_ReadStorageFile(state.saveStorage, SAVE_FILE_NAME, &gameWorld, sizeof(gameWorld));
    SDL_CloseStorage(state.saveStorage);

    SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_PROCESSING_GAME_WORLD);

    if (readResult) {
        /* again, let's just pretend that an entire game fits in 64-bits */
        SDL_Log("Game World loaded, value was %" SDL_PRIu64, gameWorld);
    }

    /* regardless of what happened above, we've reached the end of the routine */
    SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_FINAL_CHECK);

    return readResult ? 0 : -1;
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("User Storage Example", "1.0", "com.example.storage-user");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/storage/user", 640, 480, 0, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* initialize the default save state */
    SDL_SetAtomicInt(&state->currentSaveState, SAVE_STATE_UNSTARTED);
    state->storageReady = SDL_CreateSemaphore(0);

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &state = *static_cast<AppState *>(appstate);
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        if (state.saveThread) {
            SDL_Log("Ignoring interaction, save/load is in progress");
        } else {
            /* once the thread starts, it will update this to the first "real" state */
            SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_UNSTARTED);
            if (event->button.button == 1) {
                state.saveThread = SDL_CreateThread(writeSaveData, "Save Write Thread", &state);
            } else {
                state.saveThread = SDL_CreateThread(readSaveData, "Save Read Thread", &state);
            }
        }
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    float red, green, blue;
    int const saveState = SDL_GetAtomicInt(&state.currentSaveState);

    /* the main thread does not have to do much other than help the thread wait for storage to be ready and read the
     * result when the thread is finished
     */
    if (saveState == SAVE_STATE_PREPARING_STORAGE) {
        if (SDL_StorageReady(state.saveStorage)) {
            SDL_SetAtomicInt(&state.currentSaveState, SAVE_STATE_PROCESSING_STORAGE_FILE);
            SDL_SignalSemaphore(state.storageReady);
        }
    } else if (saveState == SAVE_STATE_FINAL_CHECK) {
        if (state.saveThread) {
            SDL_WaitThread(state.saveThread, &state.saveResult);
            state.saveThread = nullptr;
            if (state.saveResult == 0) {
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
            if (state.saveResult == 0) {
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
    state.renderer.setDrawColorFloat(red, green, blue, SDL_ALPHA_OPAQUE_FLOAT); /* new color, full alpha. */

    /* clear the window to the draw color. */
    state.renderer.clear();

    /* put the newly-cleared rendering on the screen. */
    state.renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    auto *state = static_cast<AppState *>(appstate);

    /* If saving/loading is still in progress, force the thread not to wait */
    SDL_SignalSemaphore(state->storageReady);
    SDL_WaitThread(state->saveThread, nullptr);
    SDL_DestroySemaphore(state->storageReady);

    delete state;
}
