// What engine.cpp and find.cpp, the two halves of the part beside the game, share.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstring>
#include <memory>
#include <string>

#include "beatsaver.h"
#include "engine.h"
#include "util.h"

namespace orb {
// engine.cpp
bool startThread(void* (*run)(void*));  // Behind the game's own threads. `run` calls beginThread() first and trim() last.
void beginThread();
void trim();  // Gives back the memory that is not used any more.
// find.cpp
bool finderReady();  // Before the first search.
std::shared_ptr<const MapCard> knownCard(const std::string& hash);  // When the page has found it. Then BeatSaver is not asked for it again.
void nowInstalled(const std::string& hash, const std::string& level);

template <size_t N>
void fill(char (&to)[N], const std::string& text) {  // As much as fits, without splitting a character.
    const std::string fits = text.size() < N ? text : clip(text, (N - 1) / 4);
    memcpy(to, fits.c_str(), fits.size() + 1);
}
}  // namespace orb
