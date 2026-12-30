// Runs the finished Song Downloader on this computer, with its own C++ library, memory, threads and network code: it looks up, loads, converts and installs maps.
//   song-downloader <song-downloader.elf> <root folder> <hash>[:<mods for maps, as a number>]...
// ORB_TEST_PORT: a server on this computer that is asked instead of BeatSaver. ORB_TEST_CA: a file with the authority that it is checked against.
// SPDX-License-Identifier: GPL-3.0-only
#define ORB_LIBRARY
#include "tests/run_ps4_program.cpp"  // Of OrBeats: the stand-in for the PS4's system.
#include "../mods/song-downloader/engine.h"

template <class F>
static F* own(const char* name) {
    auto found = ownNames.find(name);
    if (found == ownNames.end()) fprintf(stderr, "the mod has no %s\n", name), _exit(2);
    return reinterpret_cast<F*>(found->second);
}
static void say(const char* line) { fprintf(stderr, "[mod] %s\n", line); }

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    root = argv[2];
    loadProgram(argv[1]);
    auto* want = own<decltype(engine_want)>("engine_want");
    auto* state = own<decltype(engine_state)>("engine_state");
    auto* saved = own<decltype(engine_saved)>("engine_saved");
    if (const char* path = getenv("ORB_TEST_CA")) {
        std::ifstream in(path, std::ios::binary);
        const string file(std::istreambuf_iterator<char>(in), {});
        if (file.empty() || file.size() > *own<size_t>("kAuthoritiesSize")) return 2;
        memcpy(own<char>("kAuthorities"), file.data(), file.size()), *own<size_t>("kAuthoritiesSize") = file.size();
    }
    std::vector<std::pair<string, unsigned>> maps;
    for (int i = 3; i < argc; ++i) maps.push_back({string(argv[i]).substr(0, 40), strlen(argv[i]) > 41 ? unsigned(atoi(argv[i] + 41)) : 0});
    map_state now;
    if (want("0123456789012345678901234567890123456789", 0)) return fprintf(stderr, "works before its start\n"), 1;
    if (!own<decltype(engine_start)>("engine_start")(say)) return fprintf(stderr, "does not start\n"), 1;
    if (want("short", 0) || want("0123456789012345678901234567890123456789a", 0) || want("012345678901234567890123456789012345678g", 0) || state("0123456789012345678901234567890123456789", &now)) return fprintf(stderr, "takes a bad hash\n"), 1;
    for (auto& [hash, mods] : maps)
        if (!want(hash.c_str(), mods) || !want(hash.c_str(), mods)) return fprintf(stderr, "refused %s\n", hash.c_str()), 1;
    std::map<string, int> seen;
    for (bool busy = true; busy;) {
        busy = false;
        for (auto& [hash, mods] : maps) {
            if (!state(hash.c_str(), &now)) return fprintf(stderr, "forgot %s\n", hash.c_str()), 1;
            seen[hash] |= 1 << now.step;
            busy = busy || now.step < STEP_SAVED;
        }
        usleep(500);
    }
    for (int i = 0; i < 100 && memoryTaken >> 20 > 24; ++i) usleep(10'000);  // The thread gives back its memory.
    int bad = 0;
    for (auto& [hash, mods] : maps) {
        state(hash.c_str(), &now);
        printf("%s\t%s\t%s\t%s\t%d\t%#x\n", hash.c_str(), now.step == STEP_SAVED ? "saved" : "failed", now.title, now.step == STEP_SAVED ? now.level : now.why, now.again, unsigned(seen[hash]));
        bad += now.step != STEP_SAVED;
        // What can't work is not tried a second time, and what is there is not loaded again.
        if (now.step == STEP_SAVED ? !want(hash.c_str(), mods) : !now.again && want(hash.c_str(), mods)) ++failures, fprintf(stderr, "asked again: %s\n", hash.c_str());
    }
    const bool first = saved(), second = saved();
    printf("saved %d, then %d. %ld MB in use, %d problems\n", first, second, memoryTaken >> 20, failures.load());
    fflush(nullptr);
    _exit(failures ? 1 : bad ? 3 : 0);
}
