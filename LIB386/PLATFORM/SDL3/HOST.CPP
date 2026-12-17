#include "PRIVATE.H"

#include <assert.h>
#include <string.h>

struct PlatformFolderDialog {
    SDL_AtomicInt done;
    PlatformDialogResult result;
    char *path;
    char error[1024];
};

#ifdef LBA2_SDL3_TESTS
namespace {
bool (*s_messageProbe)(SDL_MessageBoxFlags, const char *, const char *) = NULL;
void (*s_folderProbe)(SDL_DialogFileCallback, void *, const char *) = NULL;
} // namespace
#endif

extern "C" {
#ifdef LBA2_SDL3_TESTS
void SDL3_SetDialogProbes(bool (*message)(SDL_MessageBoxFlags, const char *, const char *),
                          void (*folder)(SDL_DialogFileCallback, void *, const char *)) {
    s_messageProbe = message;
    s_folderProbe = folder;
}
#endif
void SDLCALL SDL3_FolderChosen(void *userdata, const char *const *files, int) {
    PlatformFolderDialog *dialog = (PlatformFolderDialog *)userdata;
    if (files == NULL) {
        dialog->result = PLATFORM_DIALOG_ERROR;
        SDL_strlcpy(dialog->error, SDL_GetError(), sizeof(dialog->error));
    } else if (files[0] == NULL || files[0][0] == '\0') {
        dialog->result = PLATFORM_DIALOG_CANCELLED;
    } else {
        dialog->path = SDL_strdup(files[0]);
        if (dialog->path) {
            dialog->result = PLATFORM_DIALOG_SELECTED;
        } else {
            dialog->result = PLATFORM_DIALOG_ERROR;
            SDL_strlcpy(dialog->error, "Unable to allocate folder dialog result", sizeof(dialog->error));
        }
    }
    /* The callback may run on an OS worker. Publish its data only after every
       field is written; the engine consumes it on the event-polling thread. */
    SDL_SetAtomicInt(&dialog->done, 1);
}

const char *SDL3_HomePath(void) { return SDL_GetUserFolder(SDL_FOLDER_HOME); }

/* iOS keeps SDL's preference path in Library/, which the player cannot reach. The
   user folder goes in Documents/ instead, which the Info.plist shows in the Files
   app: saves can be copied off the device, and they survive a re-signing tool
   giving the app another bundle ID only if the player can copy them. It is
   user/<app>/, as Android's /sdcard/lba2cc/user/<app>/ and the portable
   User/<app>/ are: the game data can sit loose in Documents/, and the build key
   keeps a demo's saves apart. The org is left out; the app's own container
   already names it. */
char *SDL3_PrefPath(const char *org, const char *app) {
#ifdef SDL_PLATFORM_IOS
    (void)org;
    const char *documents = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    if (!documents)
        return NULL;
    char *path = NULL;
    if (SDL_asprintf(&path, "%suser/%s/", documents, app) < 0)
        return NULL;
    if (!SDL_CreateDirectory(path)) {
        SDL_free(path);
        return NULL;
    }
    return path;
#else
    return SDL_GetPrefPath(org, app);
#endif
}

bool SDL3_MessageBox(PlatformMessageKind kind, const char *title, const char *message) {
    if (!SDL3_InitVideo())
        return false;
    SDL_MessageBoxFlags flags = SDL_MESSAGEBOX_INFORMATION;
    if (kind == PLATFORM_MESSAGE_WARNING)
        flags = SDL_MESSAGEBOX_WARNING;
    else if (kind == PLATFORM_MESSAGE_ERROR)
        flags = SDL_MESSAGEBOX_ERROR;
    bool shown;
#ifdef LBA2_SDL3_TESTS
    if (s_messageProbe)
        shown = s_messageProbe(flags, title, message);
    else
#endif
        shown = SDL_ShowSimpleMessageBox(flags, title, message, NULL);
    if (!shown)
        Platform_Log(PLATFORM_LOG_WARN, "Unable to show message box: %s", SDL_GetError());
    return shown;
}

PlatformFolderDialog *SDL3_AllocateFolderDialog(void) {
    PlatformFolderDialog *dialog = (PlatformFolderDialog *)SDL_calloc(1, sizeof(PlatformFolderDialog));
    if (dialog == NULL) {
        SDL_SetError("Unable to allocate folder dialog");
        return NULL;
    }
    dialog->result = PLATFORM_DIALOG_PENDING;
    return dialog;
}

PlatformFolderDialog *SDL3_BeginFolderDialog(const char *initialPath) {
    if (!SDL3_InitVideo())
        return NULL;
    PlatformFolderDialog *dialog = SDL3_AllocateFolderDialog();
    if (dialog) {
#ifdef LBA2_SDL3_TESTS
        if (s_folderProbe)
            s_folderProbe(SDL3_FolderChosen, dialog, initialPath);
        else
#endif
            SDL_ShowOpenFolderDialog(SDL3_FolderChosen, dialog, NULL, initialPath, false);
    }
    return dialog;
}

PlatformDialogResult SDL3_PollFolderDialog(PlatformFolderDialog *dialog, const char **path) {
    assert(dialog != NULL);
    if (!SDL_GetAtomicInt(&dialog->done))
        return PLATFORM_DIALOG_PENDING;
    if (path)
        *path = dialog->path;
    if (dialog->result == PLATFORM_DIALOG_ERROR)
        SDL_SetError("%s", dialog->error);
    return dialog->result;
}

void SDL3_EndFolderDialog(PlatformFolderDialog *dialog) {
    if (dialog == NULL)
        return;
    if (!SDL_GetAtomicInt(&dialog->done)) {
        Platform_Log(PLATFORM_LOG_ERROR, "Cannot release a pending folder dialog");
        return;
    }
    SDL_free(dialog->path);
    SDL_free(dialog);
}
}
