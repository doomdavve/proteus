#if !defined(_WIN32) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L // readlink under strict C17 (glibc).
#endif
#include "platform/boat_file.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <stdint.h>
#endif

bool boat_file_data_directory(char *path, size_t size)
{
    const char *base = NULL, *suffix = NULL;
#ifdef _WIN32
    base = getenv("LOCALAPPDATA");
    suffix = "/Proteus";
#elif defined(__APPLE__)
    base = getenv("HOME");
    suffix = "/Library/Application Support/Proteus";
#else
    base = getenv("XDG_DATA_HOME");
    suffix = "/proteus";
    if (!base || !base[0]) {
        base = getenv("HOME");
        suffix = "/.local/share/proteus";
    }
#endif
    if (!base || !base[0])
        return false;
    int n = snprintf(path, size, "%s%s", base, suffix);
    return n >= 0 && (size_t)n < size;
}

bool boat_file_make_directory(const char *path)
{
#ifdef _WIN32
    if (CreateDirectoryA(path, NULL))
        return true;
    return GetLastError() == ERROR_ALREADY_EXISTS && boat_file_directory_exists(path); // Or a file.
#else
    if (mkdir(path, 0755) == 0)
        return true;
    struct stat info;
    return errno == EEXIST && stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
}

static bool separator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

bool boat_file_make_directories(const char *path)
{
    char part[4096];
    size_t length = strlen(path);
    if (!length || length >= sizeof(part))
        return false;
    memcpy(part, path, length + 1);
    // Existing parents may refuse creation (a drive, a read-only root); only the result counts.
    for (size_t i = 1; i < length; ++i)
        if (separator(part[i])) {
            char saved = part[i];
            part[i] = '\0';
            boat_file_make_directory(part);
            part[i] = saved;
        }
    return boat_file_make_directory(part) || boat_file_directory_exists(part);
}

bool boat_file_directory_exists(const char *path)
{
#ifdef _WIN32
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
#endif
}

bool boat_file_executable(char *path, size_t size)
{
#if defined(_WIN32)
    DWORD length = GetModuleFileNameA(NULL, path, (DWORD)size);
    return length > 0 && length < size;
#elif defined(__APPLE__)
    uint32_t capacity = (uint32_t)size;
    return _NSGetExecutablePath(path, &capacity) == 0;
#else
    ssize_t length = readlink("/proc/self/exe", path, size);
    if (length <= 0 || (size_t)length >= size)
        return false;
    path[length] = '\0';
    return true;
#endif
}

bool boat_file_executable_directory(char *path, size_t size)
{
    if (boat_file_executable(path, size)) {
        size_t length = strlen(path);
        while (length && !separator(path[length - 1]))
            --length;
        if (length) {
            path[length] = '\0';
            return true;
        }
    }
    int n = snprintf(path, size, "./");
    return n > 0 && (size_t)n < size;
}

bool boat_file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    fclose(file);
    return true;
}

static bool read_file(
    const char *path, unsigned char *out, size_t capacity, size_t *size, bool whole)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    size_t got = fread(out, 1, capacity, file);
    bool ok = !ferror(file);
    if (ok && whole) {
        unsigned char extra;
        ok = fread(&extra, 1, 1, file) == 0 && !ferror(file); // Anything more is too large.
    }
    fclose(file);
    if (ok)
        *size = got;
    return ok;
}

bool boat_file_read(const char *path, unsigned char *out, size_t capacity, size_t *size)
{
    return read_file(path, out, capacity, size, true);
}

bool boat_file_read_prefix(const char *path, unsigned char *out, size_t capacity, size_t *size)
{
    return read_file(path, out, capacity, size, false);
}

static bool move_file(const char *from, const char *to)
{
#ifdef _WIN32
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(from, to) == 0;
#endif
}

static bool suffixed(char *out, size_t capacity, const char *path, const char *suffix)
{
    int n = snprintf(out, capacity, "%s%s", path, suffix);
    return n >= 0 && (size_t)n < capacity;
}

bool boat_file_write_atomic(const char *path, const void *bytes, size_t size)
{
    char temporary[1100], backup[1100];
    if (!suffixed(temporary, sizeof(temporary), path, ".tmp")
        || !suffixed(backup, sizeof(backup), path, ".bak"))
        return false;
    FILE *file = fopen(temporary, "wb");
    if (!file)
        return false;
    bool ok = fwrite(bytes, 1, size, file) == size;
    ok = fflush(file) == 0 && ok;
    ok = fclose(file) == 0 && ok;
    bool had = ok && boat_file_exists(path);
    if (ok && had)
        ok = move_file(path, backup);
    if (ok) {
        ok = move_file(temporary, path);
        if (!ok && had)
            move_file(backup, path); // Put the previous file back.
    }
    if (!ok)
        remove(temporary);
    return ok;
}

bool boat_file_write_save(const char *path, const void *bytes, size_t size)
{
    char folder[1100];
    if (!path || strlen(path) >= sizeof(folder))
        return false;
    snprintf(folder, sizeof(folder), "%s", path);
    char *slash = strrchr(folder, '/');
    if (slash)
        *slash = 0;
    return (!slash || !folder[0] || boat_file_make_directories(folder))
        && boat_file_write_atomic(path, bytes, size);
}

bool boat_file_set_aside(const char *path, const char *suffix)
{
    char aside[1100];
    return boat_file_exists(path) && suffixed(aside, sizeof(aside), path, suffix)
        && move_file(path, aside);
}

bool boat_file_rename(const char *from, const char *to)
{
    return !boat_file_exists(to) && move_file(from, to);
}

bool boat_file_remove_save(const char *path)
{
    char backup[1100];
    if (!suffixed(backup, sizeof(backup), path, ".bak"))
        return false;
    bool ok = true;
    if (boat_file_exists(path))
        ok = remove(path) == 0;
    if (boat_file_exists(backup))
        ok = remove(backup) == 0 && ok;
    return ok;
}

static bool listed(const char *name, const char *prefix, const char *suffix)
{
    size_t length = strlen(name), head = strlen(prefix), tail = strlen(suffix);
    return length < BOAT_FILE_NAME && length >= head + tail && !strncmp(name, prefix, head)
        && !strcmp(name + length - tail, suffix);
}

static void insert_sorted(char names[][BOAT_FILE_NAME], unsigned count, const char *name)
{
    unsigned at = count;
    while (at && strcmp(names[at - 1], name) > 0) {
        memcpy(names[at], names[at - 1], BOAT_FILE_NAME);
        --at;
    }
    snprintf(names[at], BOAT_FILE_NAME, "%s", name);
}

unsigned boat_file_list(const char *directory, const char *prefix, const char *suffix,
    char names[][BOAT_FILE_NAME], unsigned capacity)
{
    unsigned count = 0;
#ifdef _WIN32
    char pattern[1100];
    if (snprintf(pattern, sizeof(pattern), "%s/*", directory) >= (int)sizeof(pattern))
        return 0;
    WIN32_FIND_DATAA entry;
    HANDLE found = FindFirstFileA(pattern, &entry);
    if (found == INVALID_HANDLE_VALUE)
        return 0;
    do {
        if (count < capacity && listed(entry.cFileName, prefix, suffix))
            insert_sorted(names, count++, entry.cFileName);
    } while (FindNextFileA(found, &entry));
    FindClose(found);
#else
    DIR *dir = opendir(directory);
    if (!dir)
        return 0;
    for (struct dirent *entry; count < capacity && (entry = readdir(dir));)
        if (listed(entry->d_name, prefix, suffix))
            insert_sorted(names, count++, entry->d_name);
    closedir(dir);
#endif
    return count;
}
