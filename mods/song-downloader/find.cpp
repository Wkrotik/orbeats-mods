// The search on BeatSaver, with the code of OrBeats Manager. What a page shows comes from SongDownloader for Quest, src/CustomTypes/SearchEntry.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#include "find.h"

#include <orbis/libkernel.h>

#include <cstring>
#include <map>

#include "beatsaver.h"
#include "http.h"
#include "inside.h"
#include "image.h"
#include "library.h"
#include "platform.h"

namespace orb {
namespace {
constexpr char NO_MEMORY[] = "The PS4 has not enough memory for the search while the game runs.";
enum class Cover { NotAsked, Here, Given, Missing };
struct Found {
    std::shared_ptr<const MapCard> map;
    find_card shown;
    Cover cover = Cover::NotAsked;
    std::vector<uint32_t> pixels;
};
struct Results {
    std::vector<Found> cards;
    std::map<std::string, std::string> levels;  // The hash of each installed map, and its song.
    int page = 0;                               // The next one of BeatSaver.
};
// Plain data: the game's thread uses it, also before the first initializer has run.
struct {
    char words[400], why[200];
    int sort, filter, first;
    unsigned mods, round;  // round: rises with each new search.
    bool open, fresh, asked, busy, ended, running, noCovers;  // fresh: a new search, so nothing of `results` counts. | asked: for the next page.
} now;
Results* results;  // Made, changed and removed on the thread, with the lock held.
OrbisPthreadMutex guard;
bool guarded;

struct Guard {
    Guard() { scePthreadMutexLock(&guard); }
    ~Guard() { scePthreadMutexUnlock(&guard); }
};
Found* cardAt(int i) { return results && !now.fresh && i >= 0 && size_t(i) < results->cards.size() ? &results->cards[size_t(i)] : nullptr; }

// ---- What a card says

std::string plain(const std::string& text, size_t characters) {  // The game's texts would read <b> and so on. No tag starts with a "<" that has something invisible behind it.
    std::string out;
    for (char c : clip(text, characters)) {
        out += uint8_t(c) < 32 ? ' ' : c;
        if (c == '<') out += "\xE2\x80\x8B";
    }
    return out;
}
std::string wordsOf(const MapCard& card, unsigned mods) {
    static constexpr struct { const char *name, *shown; unsigned works; } TAGS[] = {{"Mapping Extensions", "ME", 2}, {"Noodle Extensions", "NE", 1}, {"Chroma", "Chroma", 4}, {"Cinema", "Cinema", 0}, {"Vivify", "Vivify", 0}};
    std::string tags, out = plain(card.artist, 40);
    for (auto& tag : TAGS)
        if (contains(card.mods, std::string(tag.name))) tags += (tags.empty() ? "" : ", ") + (tag.works & mods ? std::string(tag.shown) : format("<color=#ADADAD>%s</color>", tag.shown));  // Grey: it doesn't run here.
    if (!card.mapper.empty()) out += (out.empty() ? "[<color=#67C16F>" : " [<color=#67C16F>") + plain(card.mapper, 30) + "</color>]";
    return tags.empty() ? out : out + " [" + tags + "]";
}
Found foundOf(MapCard&& card, unsigned mods) {
    Found out;
    memset(static_cast<void*>(&out.shown), 0, sizeof out.shown);
    fill(out.shown.hash, card.hash), fill(out.shown.title, plain(card.title.empty() ? "Without a name" : card.title, 60)), fill(out.shown.words, wordsOf(card, mods));
    try {
        out.shown.ranked = parseJson(card.details).on("ranked");
    } catch (const Refuse&) {
    }
    out.map = std::make_shared<const MapCard>(std::move(card));
    return out;
}
std::map<std::string, std::string> installed() {
    std::map<std::string, std::string> out;
    try {
        for (const Entry& song : loadLibrary()) {
            const auto record = platform::readFile(BASE + "/" + song.id + "-score-source.bin", 1000);  // "ORBSSRC1", the song, 64 digits, the map: scoreRecord() of library.h.
            const size_t at = 8 + song.id.size() + 64;
            if (record && record->size() > at + MAP_HASH && record->compare(8, song.id.size(), song.id) == 0) out[record->substr(at, MAP_HASH)] = song.id;
        }
    } catch (const std::exception& e) {  // Then all of them can be downloaded.
        platform::log(std::string("the installed songs can't be read: ") + e.what());
    }
    return out;
}

// ---- The thread

// The page itself first, then the one that comes next, then the one before.
int nextCover() {
    if (now.noCovers) return -1;
    for (int k = 0; k < 3 * ON_A_PAGE; ++k)
        if (const int i = now.first + (k < 2 * ON_A_PAGE ? k : k - 3 * ON_A_PAGE); Found* card = cardAt(i))
            if (card->cover == Cover::NotAsked) return i;
    return -1;
}
std::vector<uint32_t> pixelsOf(const Bytes& file) {
    const Image image = squareImage(decodeImage(file), COVER);
    std::vector<uint32_t> out(COVER * COVER);
    for (int y = 0; y < COVER; ++y)
        for (int x = 0; x < COVER; ++x) {
            const uint8_t* from = &image.rgb[size_t(3 * ((COVER - 1 - y) * COVER + x))];
            out[size_t(y * COVER + x)] = from[0] | uint32_t(from[1]) << 8 | uint32_t(from[2]) << 16 | 0xFF000000u;
        }
    return out;
}
void searchOnce(Http& http, unsigned round, const Search& query, unsigned mods, int page) {
    std::string why;
    std::vector<Found> more;
    bool ended = false;
    try {
        std::vector<MapCard> maps = search(http, query, page);
        ended = maps.empty();
        if (!page && !query.filter)
            if (auto exact = mapByKey(http, query.text)) maps.insert(maps.begin(), std::move(*exact));
        for (MapCard& map : maps) more.push_back(foundOf(std::move(map), mods));
    } catch (const NoConnection& e) {
        why = e.what();
    } catch (const Refuse&) {
        why = "BeatSaver sent an unreadable answer.";
    } catch (const std::exception&) {
        why = NO_MEMORY;
    }
    Guard lock;
    if (round != now.round) return;  // Another search was started meanwhile.
    now.busy = false;
    if (fill(now.why, why); !why.empty()) return;
    for (Found& one : more) {  // Something new on BeatSaver can move the others to the next page.
        const bool known = std::any_of(results->cards.begin(), results->cards.end(), [&](const Found& other) { return other.map->id == one.map->id; });
        if (!known && results->cards.size() < MOST_CARDS) results->cards.push_back(std::move(one));
    }
    ++results->page, now.ended = ended || results->cards.size() >= MOST_CARDS;
}
void coverOnce(Http& http, unsigned round, int i, const std::string& url) {
    std::vector<uint32_t> pixels;
    bool lost = false;
    try {
        if (!url.empty()) pixels = pixelsOf(http.get(url, 4 << 20));
    } catch (const NoConnection&) {
        lost = true;  // Every further one would wait as long.
    } catch (const std::exception&) {
    }
    Guard lock;
    if (round != now.round) return;
    if (lost) now.noCovers = true;
    if (Found* card = cardAt(i); card && !lost) card->cover = pixels.empty() ? Cover::Missing : Cover::Here, card->pixels = std::move(pixels);
}
void work() {
    Http pages, files;
    std::map<std::string, std::string> levels = installed();
    int64_t last = platform::milliseconds();
    for (;;) {
        Search query;
        std::string url;
        unsigned round, mods;
        int page = -1, cover = -1;
        Results* old = nullptr;
        {
            Guard lock;
            if (!results) results = new Results, results->levels = std::move(levels);
            if (now.fresh) results->cards.clear(), results->page = 0, now.fresh = false;
            round = now.round, mods = now.mods;
            if (!now.open) old = results, results = nullptr, now.running = false;
            else if (now.asked) now.asked = false, page = results->page, query.text = now.words, query.sort = now.sort, query.filter = now.filter;
            else if ((cover = nextCover()) >= 0) url = results->cards[size_t(cover)].map->coverUrl;
            else if (platform::milliseconds() - last > 60'000) now.running = false;  // The connections would have expired. What was found stays.
            if (!now.running) {
                delete old;
                return;
            }
        }
        if (page >= 0) searchOnce(pages, round, query, mods, page);
        else if (cover >= 0) coverOnce(files, round, cover, url);
        else {
            platform::sleepMs(20);
            continue;
        }
        last = platform::milliseconds();
    }
}
void* begin(void*) {
    beginThread();
    try {
        work();
    } catch (const std::exception& e) {  // No memory, outside of the parts above.
        platform::log(std::string("the search has ended: ") + e.what());
        Guard lock;
        fill(now.why, std::string(NO_MEMORY)), now.busy = now.asked = now.running = false;
    }
    trim();
    return nullptr;
}
void wake() {  // With the lock held.
    if (now.running) return;
    if (!(now.running = startThread(begin))) now.busy = now.asked = false, fill(now.why, std::string("The PS4 could not start the search."));
}
}  // namespace

std::shared_ptr<const MapCard> knownCard(const std::string& hash) {
    Guard lock;
    if (results)
        for (const Found& one : results->cards)
            if (one.map->hash == hash) return one.map;
    return nullptr;
}
void nowInstalled(const std::string& hash, const std::string& level) {
    Guard lock;
    if (results) results->levels[hash] = level;
}
bool finderReady() { return guarded || (guarded = scePthreadMutexInit(&guard, nullptr, "OrBeatsFind") >= 0); }

}  // namespace orb

using namespace orb;

extern "C" const char* find_sort(int i) { return i >= 0 && size_t(i) < std::size(SORTS) ? SORTS[i].label : nullptr; }
extern "C" const char* find_filter(int i) { return i >= 0 && size_t(i) < std::size(SEARCH_FILTERS) ? SEARCH_FILTERS[i] : nullptr; }
extern "C" void find_start(const char* words, int sort, int filter, unsigned mods) {
    if (!guarded || !find_sort(sort) || !find_filter(filter)) return;
    Guard lock;
    snprintf(now.words, sizeof now.words, "%s", words), now.why[0] = 0;
    now.sort = sort, now.filter = filter, now.mods = mods, now.first = 0, ++now.round;
    now.open = now.fresh = now.asked = now.busy = true, now.ended = now.noCovers = false;
    wake();
}
extern "C" void find_more(void) {
    if (!guarded) return;
    Guard lock;
    if (!now.open || now.busy || now.ended) return;
    now.why[0] = 0, now.asked = now.busy = true, now.noCovers = false;
    wake();
}
extern "C" void find_end(void) {
    if (!guarded) return;
    Guard lock;
    if (!now.open) return;
    now.open = now.asked = now.busy = false, now.fresh = true, ++now.round;
    wake();
}
extern "C" void find_now(find_state* out) {
    *out = {};
    if (!guarded) return;
    Guard lock;
    out->cards = results && !now.fresh ? int(results->cards.size()) : 0, out->busy = now.busy, out->more = now.open && !now.ended;
    memcpy(out->why, now.why, sizeof out->why);
}
extern "C" bool find_nth(int i, find_card* out) {
    if (!guarded) return false;
    Guard lock;
    const Found* card = cardAt(i);
    if (!card) return false;
    *out = card->shown;
    if (auto level = results->levels.find(card->map->hash); level != results->levels.end()) fill(out->level, level->second);
    return true;
}
extern "C" void find_first(int i) {
    if (!guarded) return;
    Guard lock;
    if (i == now.first || !now.open) return;
    now.first = i, now.noCovers = false;
    if (nextCover() >= 0) wake();
}
extern "C" bool find_cover(int* i, uint32_t* pixels) {
    if (!guarded) return false;
    Guard lock;
    for (int k = -ON_A_PAGE; k < 2 * ON_A_PAGE; ++k)
        if (Found* card = cardAt(now.first + k); card && card->cover == Cover::Here) {
            memcpy(pixels, card->pixels.data(), 4 * COVER * COVER), card->pixels = {}, card->cover = Cover::Given;
            return *i = now.first + k, true;
        }
    return false;
}
extern "C" void find_forget(int i) {
    if (!guarded) return;
    Guard lock;
    if (Found* card = cardAt(i); card && card->cover == Cover::Given) card->cover = Cover::NotAsked;
}
