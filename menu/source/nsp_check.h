// SPDX-License-Identifier: GPL-2.0-or-later

// An NSP or a game card's dump (XCI) checked before it is used, as "Check file" checks a NUP: every NCA in it read whole and its
// SHA-256 compared with its name, which is the first half of that sum (its content id, as the console names it). A file cut
// short, a part missing or a byte damaged in copying shows as an NCA whose sum isn't its name. No keys are needed: nothing is
// decrypted. An NCZ (an NSZ's, an XCZ's) is named by the NCA it was, and isn't checked so; it is said.
// It runs on a thread of its own: a large dump is read for minutes.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "nup.h"

namespace NspCheck {

struct State {
    bool running{};
    bool done{};
    int percent{};
    std::string current;             // (the NCA being read)
    bool ok{};                       // (done: every NCA checked matched)
    int checked{}, bad{}, skipped{};
    std::vector<std::string> lines;  // (done: what was found, a line for each NCA that didn't match, and the rest)
};

/// Starts checking the file of these parts (an NSP, or an XCI with `card_dump`). Nothing if one is running.
void Start(std::vector<Nup::Part> parts, bool card_dump);
State Look();
/// The check's work on this thread, for tests.
State Run(std::vector<Nup::Part> parts, bool card_dump);

} // namespace NspCheck
