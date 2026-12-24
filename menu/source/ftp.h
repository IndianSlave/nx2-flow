// SPDX-License-Identifier: GPL-2.0-or-later

// An FTP server in the menu: the card reached from a computer with any FTP program (FileZilla, a file manager, curl), for as long as
// the menu is open, with no other homebrew. Settings, Transfer, FTP server; off unless turned on, since it opens the whole card to
// the network, with a user name and a password (menu.cfg's ftp, ftp_port, ftp_user, ftp_password).
//
// What a computer's FTP program asks of a server, written here (RFC 959, with RFC 2428's EPSV and RFC 3659's SIZE, MDTM, REST and
// MLSD): logging in, listing, going into folders, sending and taking files (a transfer cut short goes on from where it was), deleting,
// renaming, making and deleting folders. Files go over a second connection the computer opens to the console (passive mode, as
// every FTP program uses by default), or one the console opens to the computer (active mode, PORT). Each computer connected is
// served on a thread of its own; a few may be at once (a program such as FileZilla opens more than one).
//
// It uses only the C library's sockets and files, so the same code runs on a computer (tools/ftp_test.cpp, for trying it there).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Ftp {

inline constexpr int kDefaultPort = 5000;

struct Options {
    int port{kDefaultPort};
    std::string user{"nx2"};
    std::string password;   // Empty: any password is taken.
    std::string root;       // What the card's "/" is to the C library ("sdmc:" on the console; a folder on a computer).
    std::string log_file;   // Each login, file and error, as a C library path; empty: none.
};

struct State {
    bool running{};
    bool listening{};
    int port{};
    int clients{};                  // Computers connected now.
    std::uint64_t sent{}, received{}; // Bytes since it was started.
    std::string current;            // "Sending /nx2-flow/games/x.nup (12.3 MB of 4.1 GB)"
    std::vector<std::string> lines; // The last few things that happened.
};

/// Listens on options.port from now on (until Stop), on a thread of its own. Nothing if it is already on.
void Start(const Options& options);
/// Hangs up every computer connected and stops listening.
void Stop();
/// What it is doing, for the screen.
State Look();

} // namespace Ftp
