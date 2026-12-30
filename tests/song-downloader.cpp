// Runs the finished Song Downloader on this computer, with its own C++ library, memory, threads and network code: it looks up, loads, converts and installs maps.
//   song-downloader <song-downloader.elf> <root folder> <hash>[:<mods for maps, as a number>]...
//   song-downloader <song-downloader.elf> <root folder> find <what the page does>...   as in search() below
// ORB_TEST_PORT: a server on this computer that is asked instead of BeatSaver. ORB_TEST_CA: a file with the authority that it is checked against.
// SPDX-License-Identifier: GPL-3.0-only
#define ORB_LIBRARY
#include "tests/run_ps4_program.cpp"  // Of OrBeats: the stand-in for the PS4's system.
#include "../mods/song-downloader/engine.h"
#include "../mods/song-downloader/find.h"

template <class F>
static F* own(const char* name) {
    auto found = ownNames.find(name);
    if (found == ownNames.end()) fprintf(stderr, "the mod has no %s\n", name), _exit(2);
    return reinterpret_cast<F*>(found->second);
}
static void say(const char* line) { fprintf(stderr, "[mod] %s\n", line); }

// start,<words>,<sort>,<filter>,<mods> | more | first,<number> | wait: until nothing happens any more | found: until the search is done, whatever is being installed | cards | want,<hash> | end
static int search(int count, char** steps) {
    auto* now = own<decltype(find_now)>("find_now");
    find_state state;
    std::map<int, std::vector<uint32_t>> covers;
    auto take = [&] {
        std::vector<uint32_t> pixels(COVER * COVER);
        int at = -1;
        if (!own<decltype(find_cover)>("find_cover")(&at, pixels.data())) return false;
        if (covers.count(at)) ++failures, fprintf(stderr, "cover %d came twice\n", at);
        return covers[at] = pixels, true;
    };
    for (int i = 0; i < count; ++i) {
        std::vector<string> part{""};
        for (const char* c = steps[i]; *c; ++c) *c == ',' ? part.emplace_back() : part.back() += *c;
        if (part[0] == "start") covers.clear(), own<decltype(find_start)>("find_start")(part[1].c_str(), atoi(part[2].c_str()), atoi(part[3].c_str()), unsigned(atoi(part[4].c_str())));
        if (part[0] == "more") own<decltype(find_more)>("find_more")();
        if (part[0] == "end") own<decltype(find_end)>("find_end")();
        if (part[0] == "first") own<decltype(find_first)>("find_first")(atoi(part[1].c_str()));
        if (part[0] == "forget") covers.erase(atoi(part[1].c_str())), own<decltype(find_forget)>("find_forget")(atoi(part[1].c_str()));
        if (part[0] == "want" && !own<decltype(engine_want)>("engine_want")(part[1].c_str(), 0)) ++failures, fprintf(stderr, "refused %s\n", part[1].c_str());
        if (part[0] == "wait" || part[0] == "found") {
            map_state map;
            for (int quiet = 0; quiet < (part[0] == "wait" ? 25 : 10); usleep(10'000)) {
                now(&state);
                bool busy = state.busy || take();
                for (int k = 0; part[0] == "wait" && own<decltype(engine_nth)>("engine_nth")(k, &map); ++k) busy = busy || (map.step > STEP_NONE && map.step < STEP_SAVED);
                quiet = busy ? 0 : quiet + 1;
            }
        }
        if (part[0] != "cards") continue;
        now(&state);
        printf("state\t%d\t%d\t%d\t%s\n", state.cards, state.busy, state.more, state.why);
        struct find_card card;
        for (int k = 0; own<decltype(find_nth)>("find_nth")(k, &card); ++k) {
            printf("card\t%s\t%s\t%s\t%d\t%s\t", card.hash, card.title, card.words, card.ranked, card.level);
            if (auto cover = covers.find(k); cover != covers.end()) printf("%08x %08x", cover->second[0], cover->second[COVER * COVER - 1]);
            printf("\n");
        }
    }
    for (int i = 0; i < 100 && memoryTaken >> 20 > 24; ++i) usleep(10'000);
    printf("%ld MB in use, %d problems\n", memoryTaken >> 20, failures.load());
    fflush(nullptr);
    _exit(failures ? 1 : 0);
}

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
    if (argc > 3 && !strcmp(argv[3], "find")) {
        find_state none;
        int at;
        struct find_card card;
        own<decltype(find_start)>("find_start")("", 0, 0, 0), own<decltype(find_more)>("find_more")(), own<decltype(find_first)>("find_first")(5), own<decltype(find_end)>("find_end")(), own<decltype(find_now)>("find_now")(&none);
        if (none.busy || none.cards || own<decltype(find_nth)>("find_nth")(0, &card) || own<decltype(find_cover)>("find_cover")(&at, nullptr)) return fprintf(stderr, "searches before its start\n"), 1;
        if (!own<decltype(engine_start)>("engine_start")(say)) return fprintf(stderr, "does not start\n"), 1;
        return search(argc - 4, argv + 4);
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
