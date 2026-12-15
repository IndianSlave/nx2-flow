// SPDX-License-Identifier: GPL-2.0-or-later
//
// nx2-flow's stand-in for the homebrew menu (menu/standin): the way back here from a plugin's program (experimental).
//
// The homebrew loader runs sdmc:/hbmenu.nro whenever a program ends without naming another one. Installed, the stand-in is
// that file and the homebrew menu is kept as /nx2-flow/hbmenu.nro; as a plugin's program starts this menu leaves its own path
// in /nx2-flow/return.txt, and the stand-in starts it again instead of the homebrew menu (once: it removes the file). Only
// ever installed when asked to, in the settings; removed there too, which puts the homebrew menu back.

#pragma once

#include <string>

namespace Flow::StandIn {

// (paths of the card; menu/standin/source/main.c has the same three)
inline constexpr const char* kMenu = "/hbmenu.nro";
inline constexpr const char* kRealMenu = "/nx2-flow/hbmenu.nro";
inline constexpr const char* kMark = "/nx2-flow/return.txt";
/// The stand-in's name, in its NRO (menu/standin/Makefile): how it is told from the homebrew menu.
inline constexpr const char* kTitle = "hbmenu (nx2-flow stand-in)";

/// The stand-in is sdmc:/hbmenu.nro, and the homebrew menu is kept where it starts it.
bool Installed();
/// This build has the stand-in in it (the console's: not the PC preview).
bool Available();
/// Keeps the homebrew menu as kRealMenu and puts the stand-in in its place (or, when it is there already, this build's
/// stand-in over it). Each file is written beside its place, checked, and only then put there. `why` when it can't.
bool Install(std::string& why);
/// Puts the homebrew menu back as sdmc:/hbmenu.nro and removes the copy kept and any mark. `why` when it can't.
bool Remove(std::string& why);
/// As a plugin's program starts: `self` (this menu's NRO, "sdmc:/...") left for the stand-in, when it is installed.
void LeaveMark(const std::string& self);
/// As this menu starts: the mark is for one return only.
void ClearMark();

} // namespace Flow::StandIn
