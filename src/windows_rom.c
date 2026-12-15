/* Windows retail ROM gate. Never strips copier headers or trusts filenames. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdlib.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdint.h>
#include "sha256.h"
#include "user_data.h"
#include "snesrecomp_rom_identity.h"

static const wchar_t canonical[] = L"Teenage Mutant Ninja Turtles IV - Turtles in Time (USA).sfc";
static const wchar_t title[] = L"TMNT IV - Turtles in Time PC Recomp";
static void error(const wchar_t *detail) {
    MessageBoxW(NULL, detail, title, MB_OK | MB_ICONERROR);
}
/* Hold the source against writes/deletion until its verified bytes are copied. */
static unsigned char *read_rom(const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER size;
    unsigned char *data = NULL;
    DWORD got;
    if (f == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(f, &size) && size.QuadPart == 1048576) {
        data = malloc(1048576);
        if (data && (!ReadFile(f, data, 1048576, &got, NULL) || got != 1048576)) {
            free(data); data = NULL;
        }
    }
    CloseHandle(f);
    if (data) {
        unsigned char digest[32]; char hex[65];
        sha256_compute(data, 1048576, digest);
        for (int i = 0; i < 32; ++i) sprintf(hex + 2*i, "%02x", digest[i]);
        if (_stricmp(hex, SNESRECOMP_ROM_EXPECTED_SHA256)) { free(data); data = NULL; }
    }
    return data;
}
static int write_rom(const wchar_t *temp, DWORD disposition, const wchar_t *dest, const unsigned char *data) {
    DWORD written; int ok = 0;
    HANDLE f = CreateFileW(temp, GENERIC_WRITE, 0, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        ok = WriteFile(f, data, 1048576, &written, NULL) && written == 1048576 && FlushFileBuffers(f);
        CloseHandle(f);
    }
    if (ok) ok = MoveFileExW(temp, dest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(temp);
    return ok;
}
static int store_rom(const wchar_t *dir, const wchar_t *dest, const unsigned char *data) {
    wchar_t temp[MAX_PATH];
    if (!GetTempFileNameW(dir, L"rom", 0, temp)) return 0;
    return write_rom(temp, TRUNCATE_EXISTING, dest, data);
}
/* Setup step output goes to the inherited stdout handle; this is a GUI program. */
static void say(const char *line) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE); DWORD n;
    if (!out || out == INVALID_HANDLE_VALUE) return;
    WriteFile(out, line, (DWORD)strlen(line), &n, NULL);
    WriteFile(out, "\n", 1, &n, NULL);
}
/* --prepare [--game=<rom>]: RecompLauncher's windowless setup step. It never
 * opens a window or asks anything, prints "progress <0-1> <text>" lines, and
 * succeeds without the ROM when a verified copy is already imported. */
static int prepare(const wchar_t *dir, const wchar_t *dest, const wchar_t *game) {
    wchar_t lock_path[TMNT_USER_PATH_CAP], partial[TMNT_USER_PATH_CAP];
    if (!tmnt_join_w(lock_path, TMNT_USER_PATH_CAP, dir, L"tmnt-prepare.lock") ||
        !tmnt_join_w(partial, TMNT_USER_PATH_CAP, dir, L"tmnt-prepare-rom.partial")) return 1;
    /* Windows releases this lock when the process ends, even when it is killed,
     * so holding it means any partial copy left behind is from a finished run. */
    HANDLE lock = CreateFileW(lock_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (lock == INVALID_HANDLE_VALUE) {
        say("Another setup of this game is still running. Wait for it to finish, then try again.");
        return 1;
    }
    DeleteFileW(partial);
    say("progress 0.1 Checking your ROM");
    unsigned char *data = read_rom(dest);
    int rc = 0;
    if (data) say("progress 1 Already set up");
    else if (!game) {
        say("Your ROM has not been imported yet. Choose your USA ROM (.sfc) and set up again.");
        rc = 1;
    } else if (!(data = read_rom(game))) {
        say("wrong-input game This is not the original USA ROM without a copier header (1048576 bytes, CRC32 5940BD99).");
        rc = 2;
    } else {
        say("progress 0.5 Importing your ROM");
        if (write_rom(partial, CREATE_ALWAYS, dest, data)) say("progress 1 Ready to play");
        else { say("Cannot save the ROM in the game's data folder. Check the drive has free space, then set up again."); rc = 3; }
    }
    free(data);
    CloseHandle(lock);
    return rc;
}
/* The installer stages this catalog in user data. Portable installs carry
 * the same built-in package beside the executable. Seed only missing files. */
static int seed_user_files(const wchar_t *dir) {
    return tmnt_seed_user_files_w(dir);
}
/* --validate-rom and --import-rom are noninteractive release acceptance probes.
 * --prepare is the same import for RecompLauncher's setup step. */
int tmnt_windows_main(int argc, char **argv, int (*run)(int, char **)) {
    int wc; wchar_t **wa = CommandLineToArgvW(GetCommandLineW(), &wc);
    if (!wa) return 1;
    int validate = wc == 3 && !wcscmp(wa[1], L"--validate-rom");
    int import = wc == 3 && !wcscmp(wa[1], L"--import-rom");
    int rom_arg = wc == 3 && !wcscmp(wa[1], L"--rom");
    const wchar_t *given = (import || rom_arg) ? wa[2] : NULL;
    /* --game <rom> or --game=<rom> works like --rom, alone or after --prepare. */
    int prepare_mode = wc >= 2 && !wcscmp(wa[1], L"--prepare");
    int first = prepare_mode ? 2 : 1;
    const wchar_t *game = NULL;
    if (wc == first + 2 && !wcscmp(wa[first], L"--game")) game = wa[first + 1];
    else if (wc == first + 1 && !wcsncmp(wa[first], L"--game=", 7) && wa[first][7]) game = wa[first] + 7;
    if (prepare_mode && wc > 2 && !game) {
        say("Usage: --prepare [--game=<path to your USA ROM>]"); LocalFree(wa); return 1;
    }
    if (!prepare_mode && game) { given = game; rom_arg = 1; }
    if (validate) { unsigned char *p = read_rom(wa[2]); int ok = p != NULL; free(p); LocalFree(wa); return ok ? 0 : 2; }
    wchar_t dir[TMNT_USER_PATH_CAP], dest[TMNT_USER_PATH_CAP], selected[MAX_PATH] = L"";
    if (!tmnt_resolve_windows_data_dir(dir, TMNT_USER_PATH_CAP, NULL) ||
        wcslen(dir) + 65 >= MAX_PATH) { LocalFree(wa); return 1; }
    if (!tmnt_create_dirs_w(dir)) {
        if (prepare_mode) say("Cannot create the game's data folder.");
        else error(L"Não foi possível criar a pasta de dados. / Cannot create the user data folder.");
        LocalFree(wa); return 1;
    }
    if (!tmnt_join_w(dest, TMNT_USER_PATH_CAP, dir, canonical)) { LocalFree(wa); return 1; }
    if (prepare_mode) { int rc = prepare(dir, dest, game); LocalFree(wa); return rc; }
    unsigned char *data = import ? NULL : read_rom(dest);
    if (data) free(data);
    else for (;;) {
        const wchar_t *candidate = selected;
        if (import || rom_arg) candidate = given;
        else {
            OPENFILENAMEW picker = {0}; picker.lStructSize = sizeof(picker);
            picker.lpstrTitle = L"Selecione sua ROM USA original / Select your original USA ROM";
            picker.lpstrFilter = L"SNES ROM (*.sfc)\0*.sfc\0Todos os arquivos / All files\0*.*\0";
            picker.lpstrFile = selected; picker.nMaxFile = MAX_PATH;
            picker.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (!GetOpenFileNameW(&picker)) { LocalFree(wa); return 0; }
        }
        data = read_rom(candidate);
        if (!data) {
            if (import) { LocalFree(wa); return 2; }
            error(L"ROM incompatível, corrompida ou ilegível. Selecione a versão USA original sem cabeçalho (1048576 bytes).\n\nIncompatible, corrupt or unreadable ROM. Select the original USA version without a copier header (1048576 bytes).\n\nSHA-256: 5b82cdd6f2da56f43680d6a5021faebe2e06036d30602c1a7917aa414cf8b5f4");
            if (rom_arg) { LocalFree(wa); return 2; }
            continue;
        }
        int ok = store_rom(dir, dest, data); free(data);
        if (!ok) { if (!import) error(L"Não foi possível salvar a ROM. / Cannot save the ROM."); LocalFree(wa); return 3; }
        break;
    }
    LocalFree(wa);
    if (import) return 0;
    /* The retail executable manifest opts the CRT into UTF-8 paths. */
    char rom[TMNT_USER_PATH_CAP * 3], config[TMNT_USER_PATH_CAP * 3];
    wchar_t cfg[TMNT_USER_PATH_CAP];
    if (!tmnt_join_w(cfg, TMNT_USER_PATH_CAP, dir, L"config.ini")) return 1;
    if (GetFileAttributesW(cfg) == INVALID_FILE_ATTRIBUTES &&
        !WritePrivateProfileStringW(L"Graphics", L"Fullscreen", L"1", cfg)) {
        error(L"Não foi possível salvar a configuração. / Cannot save settings.");
        return 1;
    }
    if (!WideCharToMultiByte(CP_UTF8, 0, dest, -1, rom, sizeof(rom), NULL, NULL) ||
        !WideCharToMultiByte(CP_UTF8, 0, cfg, -1, config, sizeof(config), NULL, NULL)) return 1;
    if (!seed_user_files(dir) || !SetCurrentDirectoryW(dir)) {
        error(L"Cannot prepare user data. / Falha ao preparar os dados do jogador.");
        return 1;
    }
    char *args[] = {argv[0], "--launcher", "--config", config, "--rom", rom, NULL};
    return run(6, args);
}
