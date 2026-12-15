/*
 * TMNT IV Turtles in Time — desktop host shim.
 *
 * Identity and hooks, nothing else. The host itself is the framework's
 * (snesrecomp/runner/src/desktop/host_main.h): the pre-boot launcher, ROM
 * resolution and digest checks, config.ini and keybinds.ini, the window and
 * the SDL / OpenGL presenters, audio, gamepads, the in-game save-state
 * browser and rewind filmstrip, the OSD, the pacing clock, crash handlers and
 * the post-mortem report, mod packages, Generate & rebuild, and the netplay
 * barrier when the project is built with it. A fix there reaches this
 * project on a submodule pull; nothing in this file needs to change for it.
 *
 * This file used to BE the host -- a ~700-line copy made at scaffold time --
 * so every project scaffolded before a fix kept the bug. Two ports of the
 * same game, a week apart, had different hosts.
 *
 * Nothing here ever ships a ROM. The player supplies one; the host makes
 * that easy (launcher, then positional argument, then a copy beside the
 * executable, then the rom.cfg cache, then a file picker) and checks what it
 * is handed against the digests in rom_identity.txt.
 *
 * Grow this file only with what is specific to THIS title: a custom
 * presenter (prepare_frame / draw_frame), an SPC player, a pacing rule
 * (keep_pacing_debt), a Mods provider. See SnesDesktopHostGame for the
 * complete list of hooks and what each is for.
 */

#if !defined(_WIN32) && !defined(__ANDROID__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "host_main.h"
#include "game_rtl.h"
#include "common_rtl.h"
#include <string.h>
#include <stdlib.h>
#include "user_data.h"
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

static const SnesDesktopHostGame kGameHost = {
    .display_name        = "TMNT IV Turtles in Time",
    .window_title        = "TMNT IV Turtles in Time",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .expected_sha256_hex = SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex  = SNESRECOMP_ROM_EXPECTED_CRC32,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    .num_players         = 2,
    .graphics_profile    = 1,
    .display_aspect_supported = 1,
    .in_game_launcher    = 1,
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = NULL, /* USA cartridge has no battery SRAM. */
};

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
#ifdef TMNT_RETAIL_WINDOWS
static int retail_run(int argc, char **argv) { return snesrecomp_desktop_main(&kGameHost, argc, argv); }
#endif
int main(int argc, char **argv)
{
#ifdef _WIN32
#ifdef TMNT_RETAIL_WINDOWS
    /* Setup must never enter the interactive save-path error handler. */
    extern int tmnt_windows_main(int, char **, int (*)(int, char **));
    if (argc > 1 && !strcmp(argv[1], "--prepare"))
        return tmnt_windows_main(argc, argv, retail_run);
#endif
    wchar_t root[TMNT_USER_PATH_CAP], config_path[TMNT_USER_PATH_CAP], saves_path[TMNT_USER_PATH_CAP];
    char utf8[3072], user_config[3072];
    int from_recomp_launcher = 0;
    if (!tmnt_resolve_windows_data_dir(root, TMNT_USER_PATH_CAP, &from_recomp_launcher) ||
        !tmnt_create_dirs_w(root) ||
        !tmnt_join_w(config_path, TMNT_USER_PATH_CAP, root, L"config.ini") ||
        !WideCharToMultiByte(CP_UTF8, 0, config_path, -1, user_config, sizeof(user_config), NULL, NULL) ||
        !tmnt_join_w(saves_path, TMNT_USER_PATH_CAP, root, L"saves") ||
        !tmnt_create_dirs_w(saves_path) ||
        !WideCharToMultiByte(CP_UTF8, 0, saves_path, -1, utf8, sizeof(utf8), NULL, NULL) ||
        strlen(utf8) >= 1024) goto save_path_error;
    RtlSetSaveRoot(utf8);
    RtlSetQuickSaveRoot(utf8);
#endif
#ifdef TMNT_RETAIL_WINDOWS
    return tmnt_windows_main(argc, argv, retail_run);
#else
    int use_user_config = 0;
#ifdef _WIN32
    use_user_config = 1;
    if (from_recomp_launcher &&
        (!tmnt_seed_user_files_w(root) || !SetCurrentDirectoryW(root))) goto save_path_error;
#elif !defined(__ANDROID__)
    char root[TMNT_USER_PATH_CAP], saves_path[TMNT_USER_PATH_CAP], user_config[TMNT_USER_PATH_CAP];
    if (tmnt_resolve_posix_recomp_data_dir(root, sizeof(root))) {
        if (!tmnt_create_dirs_posix(root) ||
            !tmnt_join_posix(user_config, sizeof(user_config), root, "config.ini") ||
            !tmnt_join_posix(saves_path, sizeof(saves_path), root, "saves") ||
            !tmnt_create_dirs_posix(saves_path) ||
            strlen(saves_path) >= 1024 ||
            !tmnt_seed_user_files_posix(root) ||
            chdir(root) != 0) {
            fprintf(stderr, "Cannot prepare RECOMPLAUNCHER_DATA user data folder.\n");
            return 1;
        }
        RtlSetSaveRoot(saves_path);
        RtlSetQuickSaveRoot(saves_path);
        use_user_config = 1;
    }
#endif
    if (use_user_config) {
        int explicit_config = 0;
        for (int i = 1; i < argc; i++) {
            if (!strcmp(argv[i], "--config")) explicit_config = 1;
        }
        if (!explicit_config) {
            char **args = calloc((size_t)argc + 3, sizeof(*args));
            if (!args) return 1;
            for (int i = 0; i < argc; i++) args[i] = argv[i];
            args[argc] = "--config";
            args[argc + 1] = user_config;
            int result = snesrecomp_desktop_main(&kGameHost, argc + 2, args);
            free(args);
            return result;
        }
    }
    return snesrecomp_desktop_main(&kGameHost, argc, argv);
#endif
#ifdef _WIN32
save_path_error:
    MessageBoxW(NULL, L"Não foi possível preparar a pasta de dados e saves.\nCannot prepare the user data and save folder.",
                L"TMNT IV", MB_OK | MB_ICONERROR);
    return 1;
#endif
}
