// The Manager's platform.h inside the game: files, network and threads. After app/ps4/platform_ps4.cpp of OrBeats.
// SPDX-License-Identifier: GPL-3.0-only
#include <algorithm>
#include <cstring>

#include <orbis/Net.h>
#include <orbis/libkernel.h>

#include "engine.h"
#include "platform.h"
#include "util.h"

extern "C" {
int32_t sceSysmoduleIsLoadedInternal(uint32_t id);  // The toolkit's header leaves out what these take.
int32_t sceSysmoduleLoadModuleInternal(uint32_t id);
int sysctl(const int* name, unsigned count, void* old, size_t* oldSize, const void* data, size_t size);
extern const unsigned char kAuthorities[];
extern const size_t kAuthoritiesSize;
}

namespace orb {

void (*gameLog)(const char* line);

static constexpr int READ = 0, WRITE = 1, CREATE = 0x200, TRUNCATE = 0x400, FOLDER = 0x20000;
static constexpr int32_t MISSING = int32_t(0x80020002), NOT_A_FOLDER = int32_t(0x80020014), ALREADY_THERE = int32_t(0x80020011);
static constexpr int BEHIND_THE_GAME = 760;  // The game's threads are at 700 and before. 767 is the last.

void platform::log(const std::string& line) {
    if (gameLog) gameLog(clip(line, 300).c_str());
}
static Refuse failure(const char* what, const std::string& path, int code) {
    platform::log(format("%s %s: 0x%08x", what, path.c_str(), unsigned(code)));
    return Refuse(format("The PS4 could not %s %s (error 0x%08x).", what, path.c_str(), unsigned(code)));
}

// ---- Files

std::optional<Bytes> platform::readFile(const std::string& path, size_t limit) {
    if (path == resource("cacert.pem")) return Bytes(reinterpret_cast<const char*>(kAuthorities), kAuthoritiesSize);
    int file = sceKernelOpen(path.c_str(), READ, 0);
    if (file == MISSING || file == NOT_A_FOLDER) return std::nullopt;
    if (file < 0) throw failure("read", path, file);
    Bytes out;
    int code = 0;
    for (size_t step = 1 << 20;;) {
        size_t at = out.size();
        out.resize(at + step);
        code = int(sceKernelRead(file, &out[at], step));
        out.resize(at + size_t(std::max(0, code)));
        if (code <= 0 || out.size() > limit) break;
    }
    sceKernelClose(file);
    if (code < 0) throw failure("read", path, code);
    if (out.size() > limit) throw Refuse(path + " is larger than expected.");
    return out;
}
std::optional<Bytes> platform::readStart(const std::string& path, size_t bytes, size_t& size) {
    auto all = readFile(path, 64 << 20);
    if (!all) return std::nullopt;
    size = all->size(), all->resize(std::min(size, bytes));
    return all;
}
void platform::writeFile(const std::string& path, const Bytes& data) {
    int file = sceKernelOpen(path.c_str(), WRITE | CREATE | TRUNCATE, 0777);
    if (file < 0) throw failure("write", path, file);
    sceKernelFchmod(file, 0777);  // The game's umask removes every permission, and the Manager has to be able to replace it.
    int code = 0;
    for (size_t done = 0; done < data.size(); done += size_t(code)) {
        code = int(sceKernelWrite(file, data.data() + done, std::min<size_t>(data.size() - done, 1 << 20)));
        if (code <= 0) break;
    }
    int flushed = sceKernelFsync(file);
    sceKernelClose(file);
    if (code < 0 || (!code && !data.empty())) throw failure("write", path, code);
    if (flushed < 0) throw failure("write", path, flushed);
}
bool platform::renameFile(const std::string& from, const std::string& to) {
    int code = sceKernelRename(from.c_str(), to.c_str());
    if (code < 0) log(format("rename %s: 0x%08x", to.c_str(), unsigned(code)));
    return code >= 0;
}
bool platform::removeFile(const std::string& path) { return sceKernelUnlink(path.c_str()) >= 0; }
bool platform::removeFolder(const std::string& path) { return sceKernelRmdir(path.c_str()) >= 0; }
bool platform::makeFolder(const std::string& path) {
    int code = sceKernelMkdir(path.c_str(), 0777);
    if (code >= 0) sceKernelChmod(path.c_str(), 0777);
    return code >= 0 || code == ALREADY_THERE;
}
bool platform::exists(const std::string& path) {
    int file = sceKernelOpen(path.c_str(), READ, 0);
    if (file >= 0) sceKernelClose(file);
    return file >= 0;
}
std::vector<std::string> platform::listFolder(const std::string& path) {
    std::vector<std::string> out;
    int file = sceKernelOpen(path.c_str(), READ | FOLDER, 0);
    if (file < 0) return out;
    std::vector<char> buffer(65536);
    for (int size; (size = sceKernelGetdents(file, buffer.data(), int(buffer.size()))) > 0;)
        for (int at = 0; at + 8 < size;) {  // Number (4), entry size (2), type (1), name length (1), name.
            uint16_t entry;
            memcpy(&entry, &buffer[size_t(at) + 4], 2);
            size_t name = uint8_t(buffer[size_t(at) + 7]);
            if (entry < 8 || at + entry > size || name > size_t(entry) - 8) break;
            out.emplace_back(&buffer[size_t(at) + 8], name);
            at += entry;
        }
    sceKernelClose(file);
    return out;
}

// ---- Network: sockets of its own. The game's connections are left alone.

namespace {
struct Address {  // The system's sockaddr_in.
    uint8_t size = 16, family = 2;
    uint16_t port = 0;
    uint32_t ip = 0;
    uint16_t virtualPort = 0;
    uint8_t rest[6] = {};
};
static_assert(sizeof(Address) == 16);
}  // namespace

static platform::Mutex resolving;  // One thread installs maps, another one searches. They share the pool.
static bool addressOf(const std::string& host, OrbisNetInAddr& ip) {
    static int pool = -1;
    platform::Locked lock(resolving);
    if (pool < 0) {
        const uint32_t NET = 0x8000001c;  // It stays loaded: others use it, too.
        if (sceSysmoduleIsLoadedInternal(NET) != 0) sceSysmoduleLoadModuleInternal(NET);
        sceNetInit();  // An error when the game has done it.
        if ((pool = sceNetPoolCreate("OrBeatsMaps", 128 * 1024, 0)) < 0) return platform::log(format("network pool: 0x%08x", unsigned(pool))), false;
    }
    int resolver = sceNetResolverCreate("OrBeatsMaps", pool, 0);
    if (resolver < 0) return platform::log(format("resolver: 0x%08x", unsigned(resolver))), false;
    int code = sceNetResolverStartNtoa(resolver, host.c_str(), &ip, 5'000'000, 3, 0);
    sceNetResolverDestroy(resolver);
    if (code < 0) platform::log(format("no address for %s: 0x%08x", host.c_str(), unsigned(code)));
    return code >= 0;
}
int platform::connectTo(const std::string& host, int port) {
    OrbisNetInAddr ip{};
    if (!addressOf(host, ip)) return -1;
    int s = sceNetSocket("OrBeatsMaps", 2, 1, 0);
    if (s < 0) return log(format("socket: 0x%08x", unsigned(s))), -1;
    int wait = 15'000'000, on = 1;  // Microseconds.
    sceNetSetsockopt(s, 0xFFFF, 0x1005, &wait, sizeof wait);  // Send and receive timeouts.
    sceNetSetsockopt(s, 0xFFFF, 0x1006, &wait, sizeof wait);
    sceNetSetsockopt(s, 0xFFFF, 0x0800, &on, sizeof on);  // A closed connection is an error, not a signal.
    Address to;
    to.port = __builtin_bswap16(uint16_t(port)), to.ip = ip.s_addr;
    const int code = sceNetConnect(s, reinterpret_cast<const OrbisNetSockaddr*>(&to), sizeof to);
    if (code >= 0) return s;
    log(format("connect %s: 0x%08x", host.c_str(), unsigned(code)));
    sceNetSocketClose(s);
    return -1;
}
int platform::sendTo(int s, const void* data, size_t size) { return sceNetSend(s, data, size, 0); }
int platform::receiveFrom(int s, void* data, size_t size) { return sceNetRecv(s, data, size, 0); }
void platform::disconnect(int s) { sceNetSocketClose(s); }

// ---- Threads, time and the rest

platform::Mutex::Mutex() {
    if (scePthreadMutexInit(reinterpret_cast<OrbisPthreadMutex*>(&handle), nullptr, "OrBeatsMaps") < 0) throw Refuse("The PS4 could not create a lock.");
}
platform::Mutex::~Mutex() { scePthreadMutexDestroy(reinterpret_cast<OrbisPthreadMutex*>(&handle)); }
void platform::Mutex::lock() { scePthreadMutexLock(reinterpret_cast<OrbisPthreadMutex*>(&handle)); }
void platform::Mutex::unlock() { scePthreadMutexUnlock(reinterpret_cast<OrbisPthreadMutex*>(&handle)); }

namespace {
struct Start {
    void* (*run)(void*);
    void* argument;
};
void* runBehind(void* start) {
    const Start it = *static_cast<Start*>(start);
    delete static_cast<Start*>(start);
    scePthreadSetprio(scePthreadSelf(), BEHIND_THE_GAME);
    return it.run(it.argument);
}
}  // namespace
void* platform::startThread(const char*, void* (*run)(void*), void* argument) {
    OrbisPthreadAttr attributes;
    OrbisPthread thread;
    int code = scePthreadAttrInit(&attributes);
    if (code >= 0) {
        auto* start = new Start{run, argument};
        code = scePthreadAttrSetstacksize(&attributes, 2 << 20);
        if (code >= 0) code = scePthreadCreate(&thread, &attributes, runBehind, start, "OrBeatsMaps");
        if (code < 0) delete start;
        scePthreadAttrDestroy(&attributes);
    }
    if (code < 0) throw Refuse(format("The PS4 could not start a thread (error 0x%08x).", unsigned(code)));
    return reinterpret_cast<void*>(thread);
}
void platform::waitForThread(void* thread) { scePthreadJoin(reinterpret_cast<OrbisPthread>(thread), nullptr); }
void platform::sleepMs(int milliseconds) { sceKernelUsleep(uint32_t(milliseconds) * 1000); }

int64_t platform::unixTime() {
    OrbisKernelTimeval now{};
    sceKernelGettimeofday(&now);
    return int64_t(now.tv_sec);
}
int64_t platform::milliseconds() { return int64_t(sceKernelGetProcessTime() / 1000); }
bool platform::randomBytes(void* out, size_t size) {
    static const int NAME[] = {1, 37};  // kern.arandom
    auto* to = static_cast<uint8_t*>(out);
    while (size) {
        size_t part = std::min<size_t>(size, 64);
        if (sysctl(NAME, 2, to, &part, nullptr, 0) || !part) break;
        to += part, size -= part;
    }
    if (!size) return true;
    int file = sceKernelOpen("/dev/urandom", READ, 0);
    int got = file < 0 ? -1 : int(sceKernelRead(file, to, size));
    if (file >= 0) sceKernelClose(file);
    return got == int(size);
}
std::string platform::resource(const char* name) { return std::string("in this mod: ") + name; }
std::vector<std::string> platform::fallbackFonts() { return {}; }
int platform::openSound() { throw Refuse("no sound here"); }
bool platform::playSound(int, const int16_t*) { return false; }
void platform::closeSound(int) {}

}  // namespace orb
