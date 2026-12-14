#ifndef TMNT_USER_DATA_H
#define TMNT_USER_DATA_H

#if !defined(_WIN32) && !defined(__ANDROID__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wchar.h>

#define TMNT_USER_PATH_CAP 1024

static void tmnt_normalize_trim_w(wchar_t *path) {
    size_t len = wcslen(path);
    for (size_t i = 0; i < len; ++i) {
        if (path[i] == L'/') path[i] = L'\\';
    }
    while (len > 0 && path[len - 1] == L'\\') {
        if (len == 1 || (len == 3 && path[1] == L':') || (len == 2 && path[0] == L'\\')) break;
        path[--len] = L'\0';
    }
}

static int tmnt_join_w(wchar_t *out, size_t cap, const wchar_t *dir, const wchar_t *rel) {
    size_t dlen = wcslen(dir);
    size_t rlen = wcslen(rel);
    int need_sep = dlen > 0 && dir[dlen - 1] != L'\\' && dir[dlen - 1] != L'/';
    if (dlen + (size_t)need_sep + rlen >= cap) return 0;
    memcpy(out, dir, dlen * sizeof(wchar_t));
    if (need_sep) out[dlen++] = L'\\';
    memcpy(out + dlen, rel, (rlen + 1) * sizeof(wchar_t));
    return 1;
}

static int tmnt_create_dirs_w(const wchar_t *path) {
    wchar_t buf[TMNT_USER_PATH_CAP];
    size_t len = wcslen(path);
    if (!len || len >= TMNT_USER_PATH_CAP) return 0;
    memcpy(buf, path, (len + 1) * sizeof(wchar_t));
    for (wchar_t *p = buf; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            if (p == buf || (p == buf + 2 && buf[1] == L':')) continue;
            if (p == buf + 1 && buf[0] == L'\\') continue;
            *p = L'\0';
            CreateDirectoryW(buf, NULL);
            *p = L'\\';
        }
    }
    if (CreateDirectoryW(buf, NULL) || GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    DWORD attr = GetFileAttributesW(buf);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

/* RecompLauncher sets RECOMPLAUNCHER_DATA to a per-game folder it backs up
 * and preserves across updates and uninstalls. When set and non-empty, store
 * all user data there directly; otherwise use %LOCALAPPDATA%\TMNTIVRecomp. */
static int tmnt_resolve_windows_data_dir(wchar_t *out, size_t cap, int *from_recomp_launcher) {
    wchar_t raw[TMNT_USER_PATH_CAP];
    if (from_recomp_launcher) *from_recomp_launcher = 0;
    DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", raw, TMNT_USER_PATH_CAP);
    if (n >= TMNT_USER_PATH_CAP) return 0;
    if (n > 0 && raw[0] != L'\0') {
        for (DWORD i = 0; i < n; ++i) {
            if (raw[i] == L'/') raw[i] = L'\\';
        }
        if (!_wfullpath(out, raw, cap)) return 0;
        tmnt_normalize_trim_w(out);
        if (out[0] == L'\0') return 0;
        if (from_recomp_launcher) *from_recomp_launcher = 1;
        return 1;
    }
    n = GetEnvironmentVariableW(L"LOCALAPPDATA", raw, TMNT_USER_PATH_CAP);
    if (!n || n >= TMNT_USER_PATH_CAP) return 0;
    tmnt_normalize_trim_w(raw);
    return tmnt_join_w(out, cap, raw, L"TMNTIVRecomp");
}

static int tmnt_seed_user_files_w(const wchar_t *dir) {
    const wchar_t *package_rel = L"mods\\preloaded\\packages\\tmnt.cheats\\1.0.0";
    const wchar_t *manifest_rel = L"mods\\preloaded\\packages\\tmnt.cheats\\1.0.0\\manifest.toml";
    wchar_t exe_dir[TMNT_USER_PATH_CAP], source[TMNT_USER_PATH_CAP];
    wchar_t folder[TMNT_USER_PATH_CAP], dest[TMNT_USER_PATH_CAP];
    DWORD n = GetModuleFileNameW(NULL, exe_dir, TMNT_USER_PATH_CAP);
    if (!n || n >= TMNT_USER_PATH_CAP) return 0;
    wchar_t *last = wcsrchr(exe_dir, L'\\');
    if (!last) return 0;
    if (last == exe_dir + 2 && exe_dir[1] == L':') last[1] = L'\0';
    else *last = L'\0';
    if (!tmnt_join_w(source, TMNT_USER_PATH_CAP, exe_dir, L"keybinds.ini") ||
        !tmnt_join_w(dest, TMNT_USER_PATH_CAP, dir, L"keybinds.ini")) return 0;
    if (GetFileAttributesW(dest) == INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesW(source) != INVALID_FILE_ATTRIBUTES &&
        !CopyFileW(source, dest, TRUE) && GetLastError() != ERROR_FILE_EXISTS) return 0;
    if (!tmnt_join_w(source, TMNT_USER_PATH_CAP, exe_dir, manifest_rel)) return 0;
    if (GetFileAttributesW(source) == INVALID_FILE_ATTRIBUTES)
        return GetLastError() == ERROR_PATH_NOT_FOUND || GetLastError() == ERROR_FILE_NOT_FOUND;
    if (!tmnt_join_w(folder, TMNT_USER_PATH_CAP, dir, package_rel) ||
        !tmnt_join_w(dest, TMNT_USER_PATH_CAP, dir, manifest_rel)) return 0;
    if (!tmnt_create_dirs_w(folder)) return 0;
    return CopyFileW(source, dest, TRUE) || GetLastError() == ERROR_FILE_EXISTS;
}
#elif !defined(__ANDROID__)
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

#define TMNT_USER_PATH_CAP 4096

static int tmnt_join_posix(char *out, size_t cap, const char *dir, const char *rel) {
    size_t dlen = strlen(dir);
    size_t rlen = strlen(rel);
    int need_sep = dlen > 0 && dir[dlen - 1] != '/';
    if (dlen + (size_t)need_sep + rlen >= cap) return 0;
    memcpy(out, dir, dlen);
    if (need_sep) out[dlen++] = '/';
    memcpy(out + dlen, rel, rlen + 1);
    return 1;
}

static int tmnt_resolve_posix_recomp_data_dir(char *out, size_t cap) {
    const char *env = getenv("RECOMPLAUNCHER_DATA");
    if (!env || !*env) return 0;
    if (env[0] == '/') {
        size_t len = strlen(env);
        if (len >= cap) return 0;
        memcpy(out, env, len + 1);
    } else {
        char cwd[TMNT_USER_PATH_CAP];
        if (!getcwd(cwd, sizeof(cwd))) return 0;
        if (!tmnt_join_posix(out, cap, cwd, env)) return 0;
    }
    size_t len = strlen(out);
    while (len > 1 && out[len - 1] == '/') out[--len] = '\0';
    return len > 0;
}

static int tmnt_create_dirs_posix(const char *path) {
    char buf[TMNT_USER_PATH_CAP];
    size_t len = strlen(path);
    if (!len || len >= sizeof(buf)) return 0;
    memcpy(buf, path, len + 1);
    for (char *p = buf + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(buf, 0755) != 0 && errno != EEXIST) return 0;
            *p = '/';
        }
    }
    if (mkdir(buf, 0755) != 0 && errno != EEXIST) return 0;
    struct stat st;
    return stat(buf, &st) == 0 && S_ISDIR(st.st_mode);
}

static int tmnt_copy_if_missing_posix(const char *src, const char *dst) {
    if (access(dst, F_OK) == 0) return 1;
    if (access(src, F_OK) != 0) return errno == ENOENT;
    int in_fd = open(src, O_RDONLY);
    if (in_fd < 0) return errno == ENOENT;
    int out_fd = open(dst, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (out_fd < 0) {
        int exists = errno == EEXIST;
        close(in_fd);
        return exists;
    }
    char buf[8192];
    ssize_t n;
    int ok = 1;
    while ((n = read(in_fd, buf, sizeof(buf))) > 0) {
        ssize_t off = 0;
        while (off < n) {
            ssize_t w = write(out_fd, buf + off, (size_t)(n - off));
            if (w <= 0) { ok = 0; break; }
            off += w;
        }
        if (!ok) break;
    }
    if (n < 0) ok = 0;
    if (close(out_fd) != 0) ok = 0;
    close(in_fd);
    if (!ok) unlink(dst);
    return ok;
}

static int tmnt_seed_user_files_from_posix(const char *exe_dir, const char *dir) {
    const char *package_rel = "mods/preloaded/packages/tmnt.cheats/1.0.0";
    const char *manifest_rel = "mods/preloaded/packages/tmnt.cheats/1.0.0/manifest.toml";
    char source[TMNT_USER_PATH_CAP], folder[TMNT_USER_PATH_CAP], dest[TMNT_USER_PATH_CAP];
    if (!tmnt_join_posix(source, sizeof(source), exe_dir, "keybinds.ini") ||
        !tmnt_join_posix(dest, sizeof(dest), dir, "keybinds.ini")) return 0;
    if (!tmnt_copy_if_missing_posix(source, dest)) return 0;
    if (!tmnt_join_posix(source, sizeof(source), exe_dir, manifest_rel)) return 0;
    if (access(source, F_OK) != 0) return errno == ENOENT;
    if (!tmnt_join_posix(folder, sizeof(folder), dir, package_rel) ||
        !tmnt_join_posix(dest, sizeof(dest), dir, manifest_rel)) return 0;
    if (!tmnt_create_dirs_posix(folder)) return 0;
    return tmnt_copy_if_missing_posix(source, dest);
}

static int tmnt_seed_user_files_posix(const char *dir) {
    char exe_dir[TMNT_USER_PATH_CAP];
    ssize_t n = readlink("/proc/self/exe", exe_dir, sizeof(exe_dir) - 1);
    if (n <= 0 || (size_t)n >= sizeof(exe_dir)) return 1;
    exe_dir[n] = '\0';
    char *last = strrchr(exe_dir, '/');
    if (!last) return 1;
    if (last == exe_dir) last[1] = '\0';
    else *last = '\0';
    return tmnt_seed_user_files_from_posix(exe_dir, dir);
}
#endif

#endif
