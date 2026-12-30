// A map from BeatSaver, from its hash to a song on this PS4: with the same code as OrBeats Manager (app/core there), so the files are the same, too.
// What it does, and when: MultiplayerCore for Quest, src/Objects/MpLevelDownloader.cpp (EnderdracheLP/MultiplayerCore.Quest ead38e4, MIT), and SongDownloader.
// SPDX-License-Identifier: GPL-3.0-only
#include "engine.h"

#include <orbis/libkernel.h>

#include <atomic>
#include <cstring>

#include "beatsaver.h"
#include "inside.h"
#include "library.h"
#include "platform.h"
#include "util.h"

extern "C" bool runtime_ready(void);
extern "C" size_t runtime_trim(size_t* most);
extern "C" int pthread_once(int* once, void (*run)());  // In runtime.c, as for the C++ library.
using Initializer = void (*)();
extern "C" __attribute__((visibility("hidden"))) Initializer __orbeats_initializers_start[], __orbeats_initializers_end[];

namespace orb {
extern void (*gameLog)(const char* line);

namespace {
// Plain data: the game's thread reads it, also before the engine has run for the first time.
struct Map {
    char hash[MAP_HASH + 1];
    unsigned mods, asked;
    map_state state;
};
Map maps[MOST_MAPS];
unsigned asked;
bool running, saved;
OrbisPthreadMutex guard;
bool guarded;

struct Guard {
    Guard() { scePthreadMutexLock(&guard); }
    ~Guard() { scePthreadMutexUnlock(&guard); }
};
bool cleanHash(const char* text, char out[MAP_HASH + 1]) {
    for (int i = 0; i < MAP_HASH; ++i) {
        const char c = text[i] >= 'A' && text[i] <= 'F' ? char(text[i] + 32) : text[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        out[i] = c;
    }
    out[MAP_HASH] = 0;
    return !text[MAP_HASH];
}
Map* mapOf(const char* hash) {
    for (Map& map : maps)
        if (map.state.step != STEP_NONE && !strcmp(map.hash, hash)) return &map;
    return nullptr;
}
bool busy(const Map& map) { return map.state.step > STEP_NONE && map.state.step < STEP_SAVED; }
void reach(Map& map, step now) {
    Guard lock;
    map.state.step = now;
}

// The version that was asked for. BeatSaver lists only what is published, but keeps the files of older versions under their hash.
MapCard cardOf(Value reply, const std::string& hash) {
    if (Value* versions = reply.find("versions"); versions && versions->array())
        for (Value& version : versions->items())
            if (lower(version.textOr("hash", "")) == hash) std::swap(versions->items()[0], version);
    MapCard card = parseCard(reply);
    if (card.hash != hash) card.hash = hash, card.downloadUrl = "https://r2cdn.beatsaver.com/" + hash + ".zip";
    return card;
}
MapCard askFor(Http& http, const std::string& hash) {
    const Bytes reply = http.get("https://api.beatsaver.com/maps/hash/" + hash, 4 << 20);
    Value answer;
    try {
        answer = parseJson(reply);
    } catch (const Refuse&) {
        throw NoConnection("BeatSaver sent an unreadable answer.");
    }
    return cardOf(std::move(answer), hash);
}
void get(Map& map) {
    const std::string hash = map.hash;
    const int64_t start = platform::milliseconds();
    Http http;
    reach(map, STEP_LOOKING);
    const std::shared_ptr<const MapCard> known = knownCard(hash);
    const MapCard card = known ? *known : askFor(http, hash);
    {
        Guard lock;
        fill(map.state.title, card.title), map.state.percent = -1, map.state.step = STEP_LOADING;
    }
    const Files files = download(http, card, [&](size_t done, size_t total) {
        const int percent = total ? int(done * 100 / total) : -1;
        if (__atomic_load_n(&map.state.percent, __ATOMIC_RELAXED) != percent) __atomic_store_n(&map.state.percent, percent, __ATOMIC_RELAXED);
    });
    const int64_t loaded = platform::milliseconds();
    reach(map, STEP_CONVERTING);
    const Converted made = convertMap(files, map.mods);
    const Prepared song = prepareSong(files, made, card.details, card.hash);
    installSong(song, "");  // An older version of the map stays: the game may have its files open.
    platform::log(format("%s \"%s\" is on this PS4: %d ms to load, %d ms to convert%s%s", card.id.c_str(), card.title.c_str(), int(loaded - start), int(platform::milliseconds() - loaded),
                         made.changes.empty() ? "" : ". It plays with changes: ", join(made.changes, "; ").c_str()));
    nowInstalled(hash, song.entry.id);
    Guard lock;
    fill(map.state.level, song.entry.id);
    map.state.step = STEP_SAVED, saved = true;
}
void fail(Map& map, std::string why, bool again) {
    static const std::string MANAGER = "which you can install in Mods";  // The converter says it for a page of the Manager.
    if (const size_t at = why.find(MANAGER); at != why.npos) why.replace(at, MANAGER.size(), "which you can install in OrBeats Manager");
    if (!why.empty()) why[0] = char(why[0] >= 'a' && why[0] <= 'z' ? why[0] - 32 : why[0]);  // The converter's reasons are parts of a sentence.
    if (!why.empty() && why.back() != '.') why += '.';
    platform::log(std::string(map.hash) + " can't be installed: " + why);
    Guard lock;
    fill(map.state.why, why);
    map.state.again = again, map.state.step = STEP_FAILED;
}
void work() {
    for (;;) {
        Map* next = nullptr;
        {
            Guard lock;
            for (Map& map : maps)
                if (map.state.step == STEP_WAITING && (!next || map.asked < next->asked)) next = &map;
            if (!next) {
                running = false;
                return;
            }
        }
        try {
            get(*next);
        } catch (const NoConnection& e) {
            fail(*next, e.what(), true);
        } catch (const std::bad_alloc&) {
            fail(*next, "The PS4 has not enough memory for this map while the game runs.", true);
        } catch (const std::exception& e) {
            fail(*next, e.what(), false);
        } catch (...) {
            fail(*next, "Something unexpected happened.", false);
        }
        trim();
    }
}
void* begin(void*) {
    beginThread();
    work();
    return nullptr;
}
}  // namespace

void beginThread() {
    static int once;
    scePthreadSetprio(scePthreadSelf(), 760);
    pthread_once(&once, [] {
        for (Initializer* p = __orbeats_initializers_start; p != __orbeats_initializers_end; ++p) (*p)();
    });
}
void trim() {
    size_t most = 0;
    const size_t left = runtime_trim(&most);
    platform::log(format("memory: up to %d MB, %d MB kept", int(most >> 20), int(left >> 20)));
}
bool startThread(void* (*run)(void*)) {
    OrbisPthreadAttr attributes;
    OrbisPthread thread;
    if (scePthreadAttrInit(&attributes) < 0) return false;
    scePthreadAttrSetstacksize(&attributes, 2 << 20);
    const bool started = scePthreadCreate(&thread, &attributes, run, nullptr, "OrBeatsMaps") == 0;
    scePthreadAttrDestroy(&attributes);
    if (started) scePthreadDetach(thread);
    return started;
}
}  // namespace orb

using namespace orb;

extern "C" bool engine_start(void (*log)(const char*)) {
    gameLog = log;
    return guarded = scePthreadMutexInit(&guard, nullptr, "OrBeatsMaps") >= 0 && runtime_ready() && finderReady();
}
extern "C" bool engine_want(const char* text, unsigned mods) {
    char hash[MAP_HASH + 1];
    if (!guarded || !cleanHash(text, hash)) return false;
    Guard lock;
    Map* map = mapOf(hash);
    if (map && (busy(*map) || map->state.step == STEP_SAVED)) return true;
    if (map && !map->state.again && map->mods == mods) return false;  // It would fail the same way.
    if (!map) {  // A free place, or the one that nobody has asked for in the longest time.
        for (Map& one : maps)
            if (!busy(one) && (!map || (map->state.step != STEP_NONE && (one.state.step == STEP_NONE || one.asked < map->asked)))) map = &one;
        if (!map) return false;
    }
    memset(static_cast<void*>(map), 0, sizeof *map);
    memcpy(map->hash, hash, sizeof hash), map->mods = mods, map->asked = ++asked, map->state.step = STEP_WAITING;
    if (!running && !(running = startThread(begin))) return map->state.step = STEP_NONE, false;
    return true;
}
extern "C" bool engine_state(const char* text, map_state* out) {
    char hash[MAP_HASH + 1];
    if (!guarded || !cleanHash(text, hash)) return false;
    Guard lock;
    const Map* map = mapOf(hash);
    if (map) *out = map->state;
    return map;
}
extern "C" bool engine_nth(int i, map_state* out) {
    if (!guarded || i < 0 || i >= MOST_MAPS) return false;
    Guard lock;
    *out = maps[i].state;
    return true;
}
extern "C" bool engine_saved(void) {
    if (!guarded) return false;
    Guard lock;
    const bool now = saved;
    saved = false;
    return now;
}
