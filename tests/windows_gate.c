/* Compile with the same generated identity header as the retail executable.
 * Run from a temporary folder containing the staged cheat manifest. */
#include "../src/windows_rom.c"
#include <assert.h>
int main(void) {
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
    puts("PASS: catalog seed, preservation, missing/short/wrong digest ROM");
    return 0;
}
