// SPDX-License-Identifier: GPL-2.0-or-later

// Fixes for a game run in another title's place (LayeredFS): what it asks of the system as itself that the title it runs as
// can't give it, changed in its code by an IPS patch (exefs_patches/nx2-host-fixes/<build id>.ips), made by the menu as the game
// starts. Only what nothing else answers: the service stand-in answers the services the title isn't allowed, and saves, cache
// storage and the language are the start's own (lfs/). Each fix is found by the game's imports (its code calling a function of
// the SDK by name), and only made where its shape is the expected one:
//   - play statistics (nn::pdm::QueryApplicationPlayStatistics): asked as the title, the answer is the title's or a refusal; the
//     call is made to answer 0 (none played), as a game that was never played sees it.
//   - temporary storage (nn::fs::MountTemporaryStorage, mounted as "savt"): a title whose control data has none can't mount it,
//     and the game closes; the mount is made to answer success and its name made "save", so its files go in its save.

#pragma once

#include <string>
#include <vector>

namespace Flow {

struct HostFixes {
    std::vector<std::string> made;  // (each fix made, in words)
    std::string why;                // (why none could be looked for: no exefs/main, a damaged one...)
};

/// The fixes for a game folder (exefs/main, as C library paths: "sdmc:/..."), written to <data>/exefs_patches/nx2-host-fixes/
/// as <build id>.ips, or that file taken away when none is needed.
HostFixes MakeHostFixes(const std::string& game_dir, const std::string& data_dir);

/// The same on main's bytes (an NSO file), for tests: the IPS (empty when no fix is made) and its file name's build id.
std::vector<unsigned char> HostFixIps(const std::vector<unsigned char>& nso, std::string& build_id, HostFixes& out);

/// (tests) The calls in main's code to the import of this name, and the stubs they go through: "<calls> <stubs>".
std::string HostFixCalls(const std::vector<unsigned char>& nso, const char* name);

} // namespace Flow
