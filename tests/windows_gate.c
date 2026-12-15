/* Compile with the same generated identity header as the retail executable.
 * Run from a temporary folder containing the staged cheat manifest. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static int interrupt_copy;
static BOOL WINAPI gate_write(HANDLE f, LPCVOID bytes, DWORD size, LPDWORD n, LPOVERLAPPED o) {
    if (interrupt_copy && size == 1048576) {
        if (!WriteFile(f, bytes, size / 2, n, o)) ExitProcess(78);
        ExitProcess(77);
    }
    return WriteFile(f, bytes, size, n, o);
}
#define WriteFile gate_write
#include "../src/windows_rom.c"
#undef WriteFile
#include <assert.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "interrupt")) {
        static unsigned char synthetic[1048576];
        wchar_t cwd[MAX_PATH], dest[MAX_PATH];
        assert(GetCurrentDirectoryW(MAX_PATH, cwd) < MAX_PATH);
        assert(tmnt_join_w(dest, MAX_PATH, cwd, L"copy.bin"));
        interrupt_copy = 1;
        store_rom(cwd, dest, synthetic);
        return 79;
    }
    wchar_t dir[MAX_PATH];
    assert(GetCurrentDirectoryW(MAX_PATH, dir) < MAX_PATH - 110);
    wcscat_s(dir, MAX_PATH, L"\\test-user");
    assert(CreateDirectoryW(dir, NULL));
    FILE *legacy = fopen("keybinds.ini", "wb");
    assert(legacy && fputs("original", legacy) >= 0);
    fclose(legacy);
    assert(seed_user_files(dir));
    legacy = fopen("keybinds.ini", "wb");
    assert(legacy && fputs("replacement", legacy) >= 0);
    fclose(legacy);
    const char *file = "test-user/mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml";
    FILE *fp = fopen(file, "rb");
    assert(fp && fgetc(fp) == 'f');
    fclose(fp);
    fp = fopen(file, "wb");
    assert(fp && fputs("user", fp) >= 0);
    fclose(fp);
    assert(seed_user_files(dir));
    fp = fopen(file, "rb");
    assert(fp && fgetc(fp) == 'u');
    fclose(fp);
    fp = fopen("test-user/keybinds.ini", "rb");
    assert(fp && fgetc(fp) == 'o');
    fclose(fp);
    wchar_t prev_recomp[TMNT_USER_PATH_CAP], prev_local[TMNT_USER_PATH_CAP], resolved[TMNT_USER_PATH_CAP];
    DWORD had_recomp = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", prev_recomp, TMNT_USER_PATH_CAP);
    DWORD had_local = GetEnvironmentVariableW(L"LOCALAPPDATA", prev_local, TMNT_USER_PATH_CAP);
    int from_rl = 0;
    assert(SetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", NULL));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", L"C:\\test-local"));
    assert(tmnt_resolve_windows_data_dir(resolved, TMNT_USER_PATH_CAP, &from_rl));
    assert(!from_rl && !wcscmp(resolved, L"C:\\test-local\\TMNTIVRecomp"));
    assert(SetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", L"D:/portable-game/recompdata/"));
    assert(tmnt_resolve_windows_data_dir(resolved, TMNT_USER_PATH_CAP, &from_rl));
    assert(from_rl && !wcscmp(resolved, L"D:\\portable-game\\recompdata"));
    assert(SetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", had_recomp ? prev_recomp : NULL));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", had_local ? prev_local : NULL));
    assert(!read_rom(L"absent.sfc"));
    fp = fopen("invalid.sfc", "wb");
    assert(fp && fputc(0, fp) == 0);
    fclose(fp);
    assert(!read_rom(L"invalid.sfc"));
    fp = fopen("invalid.sfc", "ab");
    assert(fp);
    for (int i = 1; i < 1048576; ++i) fputc(0, fp);
    fclose(fp);
    assert(!read_rom(L"invalid.sfc"));
    wchar_t pdir[MAX_PATH], pdest[MAX_PATH], plock[MAX_PATH], ppartial[MAX_PATH];
    assert(GetCurrentDirectoryW(MAX_PATH, pdir) < MAX_PATH - 120);
    wcscat_s(pdir, MAX_PATH, L"\\prepare-user");
    assert(CreateDirectoryW(pdir, NULL));
    assert(tmnt_join_w(pdest, MAX_PATH, pdir, canonical));
    assert(tmnt_join_w(plock, MAX_PATH, pdir, L"tmnt-prepare.lock"));
    assert(tmnt_join_w(ppartial, MAX_PATH, pdir, L"tmnt-prepare-rom.partial"));
    fp = _wfopen(ppartial, L"wb");
    assert(fp && fputs("cut short", fp) >= 0);
    fclose(fp);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE log = CreateFileW(L"prepare-out.txt", GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    assert(log != INVALID_HANDLE_VALUE && SetStdHandle(STD_OUTPUT_HANDLE, log));
    assert(prepare(pdir, pdest, NULL) == 1);
    assert(SetStdHandle(STD_OUTPUT_HANDLE, out));
    char said[512] = {0}; DWORD got;
    assert(SetFilePointer(log, 0, NULL, FILE_BEGIN) == 0 && ReadFile(log, said, sizeof(said) - 1, &got, NULL));
    CloseHandle(log);
    assert(strstr(said, "\nwrong-input game Your ROM has not been imported yet. Choose your USA ROM (.sfc).\n"));
    fp = _wfopen(ppartial, L"rb");
    assert(fp && fgetc(fp) == 'c');
    fclose(fp);
    assert(!tmnt_create_dirs_w(ppartial));
    assert(GetFileAttributesW(plock) == INVALID_FILE_ATTRIBUTES);
    assert(prepare(pdir, pdest, L"invalid.sfc") == 2);
    assert(GetFileAttributesW(pdest) == INVALID_FILE_ATTRIBUTES);
    fp = _wfopen(plock, L"wb");
    assert(fp && fputs("keep", fp) >= 0);
    fclose(fp);
    assert(prepare(pdir, pdest, NULL) == 1);
    fp = _wfopen(plock, L"rb");
    assert(fp && fgetc(fp) == 'k');
    fclose(fp);
    assert(DeleteFileW(plock));
    HANDLE held = CreateFileW(plock, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    assert(held != INVALID_HANDLE_VALUE);
    assert(prepare(pdir, pdest, L"invalid.sfc") == 1);
    CloseHandle(held);
    wchar_t app[MAX_PATH], cmd[] = L"gate interrupt";
    STARTUPINFOW si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof si;
    assert(GetModuleFileNameW(NULL, app, MAX_PATH));
    assert(CreateProcessW(app, cmd, NULL, NULL, FALSE, 0, NULL, pdir, &si, &pi));
    assert(WaitForSingleObject(pi.hProcess, 30000) == WAIT_OBJECT_0);
    DWORD code;
    assert(GetExitCodeProcess(pi.hProcess, &code) && code == 77);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    assert(GetFileAttributesW(L"prepare-user\\copy.bin") == INVALID_FILE_ATTRIBUTES);
    WIN32_FIND_DATAW found;
    assert(FindFirstFileW(L"prepare-user\\tmnt-*.tmp", &found) == INVALID_HANDLE_VALUE);
    assert(GetLastError() == ERROR_FILE_NOT_FOUND);
    puts("PASS: catalog seed, preservation, missing/short/wrong digest ROM, prepare step");
    return 0;
}
