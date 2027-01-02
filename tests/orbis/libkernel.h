// The system functions that the mods use, on this computer. Files are below `disk`, and sceKernelDlsym() asks `module_symbol`.
// Including this from a test makes it the whole <orbis/libkernel.h> of the mod under test.
#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef pthread_t OrbisPthread;
typedef int OrbisKernelModule;
typedef struct { void *address; uint32_t size; int prot; } OrbisKernelModuleSegmentInfo;
typedef struct { size_t size; char name[256]; OrbisKernelModuleSegmentInfo segmentInfo[4]; uint32_t segmentCount; } OrbisKernelModuleInfo;

static char disk[] = "./orbeats-mods-XXXXXX";  // test.py runs each test in its temporary directory.
static void *(*module_symbol)(int module, const char *name);
static bool no_memory, no_thread;
static _Atomic uint64_t clock_now;  // 0: the real time.
static long mapped;         // Bytes that are not given back.

static inline const char *on_disk(const char *path) {
    static _Thread_local char out[2][512];
    static _Thread_local int n;
    snprintf(out[n ^= 1], sizeof(out[0]), "%s%s", disk, path);
    return out[n];
}
static inline int sce(int r) { return r < 0 ? (int)(0x80020000u | (unsigned)errno) : r; }
static inline int sceKernelOpen(const char *path, int flags, int mode) {
    return sce(open(on_disk(path), (flags & 3) | (flags & 0x200 ? O_CREAT : 0) | (flags & 0x400 ? O_TRUNC : 0) | (flags & 0x20000 ? O_DIRECTORY : 0), mode));
}
static inline int64_t sceKernelRead(int fd, void *to, size_t n) { return read(fd, to, n); }
static inline int64_t sceKernelWrite(int fd, const void *from, size_t n) { return write(fd, from, n < 5000 ? n : 5000); }  // Not all at once.
static inline int64_t sceKernelLseek(int fd, int64_t offset, int from) { return lseek(fd, offset, from); }
static inline int sceKernelClose(int fd) { return sce(close(fd)); }
static inline int sceKernelFchmod(int fd, int mode) { return sce(fchmod(fd, (mode_t)mode)); }
static inline int sceKernelChmod(const char *path, int mode) { return sce(chmod(on_disk(path), (mode_t)mode)); }
static inline int sceKernelMkdir(const char *path, int mode) { return sce(mkdir(on_disk(path), (mode_t)mode)); }
typedef struct stat OrbisKernelStat;
static inline int sceKernelStat(const char *path, OrbisKernelStat *out) {  // In the PS4's form: the times, then the size.
    struct stat s;
    int64_t *to = (int64_t *)out;
    if (stat(on_disk(path), &s) < 0) return sce(-1);
    return to[5] = s.st_mtim.tv_sec, to[6] = s.st_mtim.tv_nsec, to[9] = s.st_size, 0;
}
static int64_t date_now;  // 0: the real one.
static inline int sceKernelClockGettime(int clock, struct timespec *out) { const int r = clock_gettime(clock ? CLOCK_MONOTONIC : CLOCK_REALTIME, out); if (date_now) out->tv_sec = date_now; return r; }
static inline const char *sceKernelGetFsSandboxRandomWord(void) { return "abcdef"; }
static inline int sceKernelUnlink(const char *path) { return sce(unlink(on_disk(path))); }
static inline int sceKernelRename(const char *a, const char *b) { return sce(rename(on_disk(a), on_disk(b))); }
static inline int sceKernelGetdents(int fd, char *to, int size) {  // One entry a call, in the PS4's form.
    static DIR *d;
    (void)size;
    if (!d) d = fdopendir(dup(fd));
    const struct dirent *e = readdir(d);
    if (!e) { closedir(d), d = NULL; return 0; }
    const int length = (int)strlen(e->d_name), all = (8 + length + 4) & ~3;
    memset(to, 0, (size_t)all), to[4] = (char)all, to[7] = (char)length, strcpy(to + 8, e->d_name);
    return all;
}
static inline int sceKernelMmap(void *at, size_t n, int protection, int flags, int fd, int64_t offset, void **out) {
    (void)at, (void)flags, (void)fd, (void)offset;
    if (no_memory) return (int)0x8002000C;
    *out = mmap(NULL, n, protection, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (*out == MAP_FAILED) return sce(-1);
    mapped += (long)n;
    return 0;
}
__attribute__((unused)) static int sceKernelMprotect(const void *at, size_t n, int protection) { return (void)at, (void)n, (void)protection, 0; }
static inline int sceKernelMunmap(void *at, size_t n) { return mapped -= (long)n, munmap(at, n); }
static inline int sceKernelDlsym(int module, const char *name, void **out) {
    void *at = module_symbol ? module_symbol(module, name) : NULL;
    return at ? *out = at, 0 : (int)0x80020003;
}
static int listed_module;
static inline int sceKernelGetModuleList(OrbisKernelModule *out, size_t most, size_t *n) {
    if (!listed_module || !most) return *n = 0, -1;
    out[0] = listed_module, *n = 1;
    return 0;
}
static inline int sceKernelGetModuleInfo(OrbisKernelModule module, OrbisKernelModuleInfo *info) { (void)module, (void)info; return -1; }
static _Atomic uint32_t last_sleep;
static inline int sceKernelUsleep(uint32_t us) { last_sleep = us; return usleep(us < 1000 ? us : 1000); }
static inline uint64_t sceKernelGetProcessTime(void) {
    struct timespec t;
    if (clock_now) return clock_now;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
}
static inline int scePthreadCreate(OrbisPthread *thread, const void *how, void *(*run)(void *), void *with, const char *name) {
    (void)how, (void)name;
    return no_thread ? (int)0x80020023 : pthread_create(thread, NULL, run, with);
}
static inline int scePthreadDetach(OrbisPthread thread) { return pthread_detach(thread); }
static inline int scePthreadJoin(OrbisPthread thread, void **result) { return pthread_join(thread, result); }
