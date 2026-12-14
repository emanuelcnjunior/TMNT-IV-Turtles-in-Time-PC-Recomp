/* ROM-free unit test for RECOMPLAUNCHER_DATA and user data path resolution. */
#include "../src/user_data.h"
#include <assert.h>

#ifdef _WIN32
static void save_env_w(const wchar_t *name, wchar_t *buf, size_t cap, int *was_set) {
    DWORD n = GetEnvironmentVariableW(name, buf, (DWORD)cap);
    *was_set = n > 0 || GetLastError() != ERROR_ENVVAR_NOT_FOUND;
    if (n >= cap) abort();
}
static void restore_env_w(const wchar_t *name, const wchar_t *val, int was_set) {
    assert(SetEnvironmentVariableW(name, was_set ? val : NULL));
}

int main(void) {
    wchar_t prev_recomp[TMNT_USER_PATH_CAP], prev_local[TMNT_USER_PATH_CAP];
    int had_recomp = 0, had_local = 0;
    save_env_w(L"RECOMPLAUNCHER_DATA", prev_recomp, TMNT_USER_PATH_CAP, &had_recomp);
    save_env_w(L"LOCALAPPDATA", prev_local, TMNT_USER_PATH_CAP, &had_local);

    wchar_t cwd[TMNT_USER_PATH_CAP], out[TMNT_USER_PATH_CAP];
    assert(GetCurrentDirectoryW(TMNT_USER_PATH_CAP, cwd) > 0);
    wchar_t local_dir[TMNT_USER_PATH_CAP], recomp_dir[TMNT_USER_PATH_CAP];
    assert(tmnt_join_w(local_dir, TMNT_USER_PATH_CAP, cwd, L"local-profile"));
    assert(tmnt_join_w(recomp_dir, TMNT_USER_PATH_CAP, cwd, L"game/recompdata/"));

    int from_rl = -1;
    assert(SetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", NULL));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", local_dir));
    assert(tmnt_resolve_windows_data_dir(out, TMNT_USER_PATH_CAP, &from_rl));
    assert(from_rl == 0);
    wchar_t expected_local[TMNT_USER_PATH_CAP];
    assert(tmnt_join_w(expected_local, TMNT_USER_PATH_CAP, local_dir, L"TMNTIVRecomp"));
    assert(wcscmp(out, expected_local) == 0);

    assert(SetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", L""));
    assert(tmnt_resolve_windows_data_dir(out, TMNT_USER_PATH_CAP, &from_rl));
    assert(from_rl == 0);
    assert(wcscmp(out, expected_local) == 0);

    assert(SetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", recomp_dir));
    assert(tmnt_resolve_windows_data_dir(out, TMNT_USER_PATH_CAP, &from_rl));
    assert(from_rl == 1);
    wchar_t expected_recomp[TMNT_USER_PATH_CAP];
    assert(tmnt_join_w(expected_recomp, TMNT_USER_PATH_CAP, cwd, L"game\\recompdata"));
    assert(wcscmp(out, expected_recomp) == 0);
    assert(tmnt_create_dirs_w(out));
    wchar_t saves_dir[TMNT_USER_PATH_CAP];
    assert(tmnt_join_w(saves_dir, TMNT_USER_PATH_CAP, out, L"saves"));
    assert(tmnt_create_dirs_w(saves_dir));

    restore_env_w(L"RECOMPLAUNCHER_DATA", prev_recomp, had_recomp);
    restore_env_w(L"LOCALAPPDATA", prev_local, had_local);
    puts("PASS: Windows RECOMPLAUNCHER_DATA and LocalAppData path resolution");
    return 0;
}
#else
int main(void) {
    char tmp_template[] = "/tmp/tmnt-userdata-XXXXXX";
    char *base = mkdtemp(tmp_template);
    assert(base != NULL);

    char exe_dir[TMNT_USER_PATH_CAP], data_dir[TMNT_USER_PATH_CAP];
    char out[TMNT_USER_PATH_CAP], saves_dir[TMNT_USER_PATH_CAP];
    assert(tmnt_join_posix(exe_dir, sizeof(exe_dir), base, "install"));
    assert(tmnt_join_posix(data_dir, sizeof(data_dir), base, "install/recompdata/"));
    assert(tmnt_create_dirs_posix(exe_dir));

    /* Unset and empty RECOMPLAUNCHER_DATA keep normal Linux behavior. */
    assert(unsetenv("RECOMPLAUNCHER_DATA") == 0);
    assert(!tmnt_resolve_posix_recomp_data_dir(out, sizeof(out)));
    assert(setenv("RECOMPLAUNCHER_DATA", "", 1) == 0);
    assert(!tmnt_resolve_posix_recomp_data_dir(out, sizeof(out)));

    /* Relative RECOMPLAUNCHER_DATA resolves against CWD before chdir. */
    assert(chdir(base) == 0);
    assert(setenv("RECOMPLAUNCHER_DATA", "rel/recompdata///", 1) == 0);
    assert(tmnt_resolve_posix_recomp_data_dir(out, sizeof(out)));
    char expected_rel[TMNT_USER_PATH_CAP];
    assert(tmnt_join_posix(expected_rel, sizeof(expected_rel), base, "rel/recompdata"));
    assert(strcmp(out, expected_rel) == 0);

    /* Absolute RECOMPLAUNCHER_DATA trims trailing slashes and seeds missing files. */
    assert(setenv("RECOMPLAUNCHER_DATA", data_dir, 1) == 0);
    assert(tmnt_resolve_posix_recomp_data_dir(out, sizeof(out)));
    char expected_abs[TMNT_USER_PATH_CAP];
    assert(tmnt_join_posix(expected_abs, sizeof(expected_abs), base, "install/recompdata"));
    assert(strcmp(out, expected_abs) == 0);
    assert(tmnt_join_posix(saves_dir, sizeof(saves_dir), out, "saves"));
    assert(tmnt_create_dirs_posix(saves_dir));

    char pkg_dir[TMNT_USER_PATH_CAP], src_manifest[TMNT_USER_PATH_CAP], src_keys[TMNT_USER_PATH_CAP];
    assert(tmnt_join_posix(pkg_dir, sizeof(pkg_dir), exe_dir, "mods/preloaded/packages/tmnt.cheats/1.0.0"));
    assert(tmnt_create_dirs_posix(pkg_dir));
    assert(tmnt_join_posix(src_manifest, sizeof(src_manifest), pkg_dir, "manifest.toml"));
    assert(tmnt_join_posix(src_keys, sizeof(src_keys), exe_dir, "keybinds.ini"));
    FILE *fp = fopen(src_manifest, "wb");
    assert(fp && fputs("catalog-v1", fp) >= 0);
    fclose(fp);
    fp = fopen(src_keys, "wb");
    assert(fp && fputs("keys-v1", fp) >= 0);
    fclose(fp);

    assert(tmnt_seed_user_files_from_posix(exe_dir, out));
    assert(tmnt_seed_user_files_posix(out));
    char dst_manifest[TMNT_USER_PATH_CAP], dst_keys[TMNT_USER_PATH_CAP];
    assert(tmnt_join_posix(dst_manifest, sizeof(dst_manifest), out,
                           "mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml"));
    assert(tmnt_join_posix(dst_keys, sizeof(dst_keys), out, "keybinds.ini"));

    fp = fopen(dst_manifest, "wb");
    assert(fp && fputs("user-mod", fp) >= 0);
    fclose(fp);
    fp = fopen(dst_keys, "wb");
    assert(fp && fputs("user-keys", fp) >= 0);
    fclose(fp);
    assert(tmnt_seed_user_files_from_posix(exe_dir, out));
    assert(tmnt_seed_user_files_posix(out));

    char buf[32] = {0};
    fp = fopen(dst_manifest, "rb");
    assert(fp && fread(buf, 1, sizeof(buf) - 1, fp) > 0);
    fclose(fp);
    assert(strcmp(buf, "user-mod") == 0);

    memset(buf, 0, sizeof(buf));
    fp = fopen(dst_keys, "rb");
    assert(fp && fread(buf, 1, sizeof(buf) - 1, fp) > 0);
    fclose(fp);
    assert(strcmp(buf, "user-keys") == 0);

    puts("PASS: POSIX RECOMPLAUNCHER_DATA resolution, mkdir and file preservation");
    return 0;
}
#endif
