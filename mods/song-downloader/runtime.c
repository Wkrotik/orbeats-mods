// What the C++ library needs: memory and a few functions. The game's own heap is nearly full, and a map can need more than 100 MB while it is converted, so this
// takes blocks of the console's main memory and gives them back afterwards.
// Doug Lea's allocator (public domain) from OrBeats Manager. SPDX-License-Identifier: GPL-3.0-only
#include <errno.h>
#include <stdbool.h>
#include <orbis/libkernel.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { MB = 1024 * 1024, MOST_BLOCKS = 1024, PAGE = 0x4000 };
#define MOST_MEMORY ((size_t)640 * MB)
static struct { char *at; size_t size; off_t from; } g_block[MOST_BLOCKS];
static size_t g_taken, g_most;

// With the lock held. The allocator joins blocks that touch each other, and could give them back only together. So one page stays unused in front of each.
static void *take(size_t size) {
    int i = 0;
    while (i < MOST_BLOCKS && g_block[i].at) i++;
    if (i == MOST_BLOCKS || size > MOST_MEMORY) return (void *)-1;
    size = ((size + PAGE - 1) & ~(size_t)(PAGE - 1)) + PAGE;
    if (g_taken > MOST_MEMORY - size) return (void *)-1;
    void *at = NULL;
    off_t from = 0;
    if (sceKernelAllocateDirectMemory(0, (off_t)sceKernelGetDirectMemorySize(), size, PAGE, 0, &from) < 0) return (void *)-1;  // 0: normal memory
    if (sceKernelMapDirectMemory(&at, size, 3, 0, from, PAGE) < 0 || !at) { sceKernelReleaseDirectMemory(from, size); return (void *)-1; }
    memset((char *)at + PAGE, 0, size - PAGE);  // The allocator counts on it.
    g_block[i].at = at, g_block[i].size = size, g_block[i].from = from, g_taken += size;
    if (g_taken > g_most) g_most = g_taken;
    return (char *)at + PAGE;
}
static int give_back(void *start, size_t size) {  // Only whole blocks: the allocator keeps what is not taken back.
    for (int i = 0; i < MOST_BLOCKS; i++) {
        if (!g_block[i].at || g_block[i].at + PAGE != (char *)start) continue;
        if (g_block[i].size - PAGE != ((size + PAGE - 1) & ~(size_t)(PAGE - 1))) return -1;
        sceKernelMunmap(g_block[i].at, g_block[i].size), sceKernelReleaseDirectMemory(g_block[i].from, g_block[i].size);
        g_taken -= g_block[i].size, g_block[i].at = NULL;
        return 0;
    }
    return -1;
}

#define ONLY_MSPACES 1
#define USE_LOCKS 0
#define HAVE_MMAP 1
#define HAVE_MREMAP 0
#define HAVE_MORECORE 0
#define MMAP(size) take(size)
#define DIRECT_MMAP(size) take(size)
#define MUNMAP(at, size) give_back(at, size)
#define DEFAULT_GRANULARITY ((size_t)1 * MB)  // Small ones: the few small things that stay after a map keep only one of these each.
#define DEFAULT_MMAP_THRESHOLD ((size_t)256 * 1024)  // Larger ones are blocks of their own.
#define DEFAULT_TRIM_THRESHOLD ((size_t)32 * MB)
#define NO_MALLINFO 1
#define NO_MALLOC_STATS 1
#define LACKS_TIME_H 1
#define LACKS_UNISTD_H 1
#define LACKS_FCNTL_H 1
#define LACKS_SYS_PARAM_H 1
#define LACKS_SYS_MMAN_H 1
#define LACKS_SCHED_H 1
#define malloc_getpagesize ((size_t)PAGE)
#define MALLOC_FAILURE_ACTION errno = ENOMEM;
#define ABORT __builtin_trap()
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include "dlmalloc.c"
#pragma clang diagnostic pop

static mspace g_heap;
static OrbisPthreadMutex g_lock;
bool runtime_ready(void) {  // Before the first thread of the engine.
    if (g_heap) return true;
    if (scePthreadMutexInit(&g_lock, NULL, "OrBeatsMaps") < 0) return false;
    return (g_heap = create_mspace(0, 0)) != NULL;
}
// Gives back the blocks without anything in them. The allocator's own release_unused_segments() keeps most of them: its record at the end of a block can lie
// 16 bytes further in front than it expects there.
static void give_back_free_blocks(mstate m) {
    for (msegmentptr before = &m->seg, at = before->next, next; at; at = next) {
        next = at->next;
        const mchunkptr first = align_as_chunk(at->base);
        const size_t size = chunksize(first), whole = at->size;
        if (is_inuse(first) || (char *)first + size + 6 * MALLOC_ALIGNMENT < at->base + whole) { before = at; continue; }  // 6: the record, and what marks the end
        const tchunkptr large = (tchunkptr)first;
        if (first == m->dv) m->dv = 0, m->dvsize = 0;
        else { unlink_large_chunk(m, large); }
        if (give_back(at->base, whole) == 0) m->footprint -= whole, before->next = next;  // `at` was in there.
        else { insert_large_chunk(m, large, size); before = at; }
    }
}
size_t runtime_trim(size_t *most) {  // Gives back what is not used. Returns what is left. most: at once, since the last call.
    scePthreadMutexLock(&g_lock);
    give_back_free_blocks((mstate)g_heap);
    const size_t left = g_taken;
    *most = g_most, g_most = g_taken;
    scePthreadMutexUnlock(&g_lock);
    return left;
}
#define WITH_LOCK(type, call) scePthreadMutexLock(&g_lock); type p = call; scePthreadMutexUnlock(&g_lock); return p
void *malloc(size_t n) { WITH_LOCK(void *, mspace_malloc(g_heap, n)); }
void *calloc(size_t n, size_t size) { WITH_LOCK(void *, mspace_calloc(g_heap, n, size)); }
void *realloc(void *old, size_t n) { WITH_LOCK(void *, mspace_realloc(g_heap, old, n)); }
void *memalign(size_t align, size_t n) { WITH_LOCK(void *, mspace_memalign(g_heap, align, n)); }
void *aligned_alloc(size_t align, size_t n) { return memalign(align, n); }
int posix_memalign(void **out, size_t align, size_t n) {
    if (align < sizeof(void *) || (align & (align - 1))) return EINVAL;
    void *p = memalign(align, n);
    return p ? *out = p, 0 : ENOMEM;
}
void free(void *p) {
    if (!p) return;
    scePthreadMutexLock(&g_lock);
    mspace_free(g_heap, p);
    scePthreadMutexUnlock(&g_lock);
}

// ---- For libc++, libunwind and musl's number functions. The toolkit's headers are musl's, whose types for threads are not the console's: once and errno would not fit.
// Only what is used is here, over the calls that the other mods make as well.

int *__error(void);
int *__errno_location(void) { return __error(); }
int *___errno_location(void) { return __error(); }

_Noreturn static void stop(const char *why) {
    sceKernelDebugOutText(0, "[OrBeats Maps] %s\n", why);
    __builtin_trap();
}
_Noreturn void abort(void) { stop("abort"); }
_Noreturn void abort_message(const char *why, ...) { stop(why); }
_Noreturn void __assert_fail(const char *what, const char *file, int line, const char *where) { (void)file, (void)line, (void)where, stop(what); }
int __cxa_atexit(void (*f)(void *), void *of, void *in) { return (void)f, (void)of, (void)in, 0; }  // Nothing is taken down when the game ends: threads may still use it.
char *getenv(const char *name) { return (void)name, NULL; }
int strerror_r(int code, char *to, size_t room) { return (void)code, room ? *to = 0, 0 : ERANGE; }
size_t strnlen(const char *text, size_t most) { size_t n = 0; while (n < most && text[n]) n++; return n; }
long time(long *out) {
    OrbisKernelTimeval now = { 0 };
    sceKernelGettimeofday(&now);
    if (out) *out = now.tv_sec;
    return now.tv_sec;
}
int sched_yield(void) { return scePthreadYield(), 0; }

int pthread_once(int *once, void (*run)(void)) {  // 0: not yet, 1: now, 2: done
    int none = 0;
    if (__atomic_compare_exchange_n(once, &none, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE)) run(), __atomic_store_n(once, 2, __ATOMIC_RELEASE);
    while (__atomic_load_n(once, __ATOMIC_ACQUIRE) != 2) sceKernelUsleep(50);
    return 0;
}
int pthread_key_create(int *key, void (*end)(void *)) { return scePthreadKeyCreate((void *)key, (void *)end) < 0 ? ENOMEM : 0; }
void *pthread_getspecific(int key) { return scePthreadGetspecific((OrbisPthreadKey)key); }
int pthread_setspecific(int key, const void *value) { return scePthreadSetspecific((OrbisPthreadKey)key, (void *)value) < 0 ? ENOMEM : 0; }
// Held for moments only. -1: one that writes. Otherwise the number of those that read.
static int spin(int *lock, bool alone, bool wait) {
    for (;; sceKernelUsleep(50)) {
        int now = __atomic_load_n(lock, __ATOMIC_RELAXED);
        if ((alone ? !now : now >= 0) && __atomic_compare_exchange_n(lock, &now, alone ? -1 : now + 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return 0;
        if (!wait) return EBUSY;
    }
}
int pthread_mutex_lock(int *lock) { return spin(lock, true, true); }
int pthread_mutex_trylock(int *lock) { return spin(lock, true, false); }
int pthread_mutex_unlock(int *lock) { return __atomic_store_n(lock, 0, __ATOMIC_RELEASE), 0; }
int pthread_rwlock_rdlock(int *lock) { return spin(lock, false, true); }
int pthread_rwlock_wrlock(int *lock) { return spin(lock, true, true); }
int pthread_rwlock_unlock(int *lock) {
    if (__atomic_load_n(lock, __ATOMIC_RELAXED) < 0) __atomic_store_n(lock, 0, __ATOMIC_RELEASE);
    else __atomic_fetch_sub(lock, 1, __ATOMIC_RELEASE);
    return 0;
}
int pthread_cond_wait(void *that, int *lock) { return (void)that, pthread_mutex_unlock(lock), sceKernelUsleep(200), pthread_mutex_lock(lock); }  // Those who wait look again by themselves.
int pthread_cond_broadcast(void *that) { return (void)that, 0; }

// Parts of the two libraries that name these are linked, but nothing here calls them: wide letters, and files of the C library.
_Noreturn static __attribute__((used)) void never_used(void) { stop("a function that is not here"); }
#define NEVER(name) __asm__(".globl " #name "\n.hidden " #name "\n.set " #name ", never_used")
NEVER(syscall); NEVER(stderr); NEVER(fprintf); NEVER(fflush); NEVER(swprintf); NEVER(wcstod); NEVER(wcstof); NEVER(wcstold); NEVER(wcstol); NEVER(wcstoll); NEVER(wcstoul); NEVER(wcstoull);
NEVER(wctomb); NEVER(mbrtowc); NEVER(mbsinit); NEVER(strerror); NEVER(__lockfile); NEVER(__unlockfile); NEVER(__stdio_exit_needed);
NEVER(wcslen); NEVER(wmemchr); NEVER(wmemcmp); NEVER(wmemcpy); NEVER(wmemmove); NEVER(wmemset);

// The authorities that certificates are checked against: the Manager's list, from Mozilla.
#pragma clang diagnostic ignored "-Wc23-extensions"
const unsigned char kAuthorities[] = {
#embed "cacert.pem"
};
const size_t kAuthoritiesSize = sizeof(kAuthorities);
