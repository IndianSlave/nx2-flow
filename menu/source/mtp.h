// SPDX-License-Identifier: GPL-2.0-or-later

// The SD card as a computer's "portable device", over a USB cable (MTP): the console shows up in Windows' Explorer, in Linux's file
// managers (gvfs, KIO, libmtp) and on macOS with an MTP program, and files are copied to it and from it as to a phone's, with no
// network and no FTP program. Settings, Transfer, USB file transfer (MTP); while it is on, the console's USB port is the computer's.
// A game copied into the games folder is listed when the menu looks for games again (after the transfer: it does so by itself).
//
// What a computer asks of such a device (PTP, ISO 15740, with the MTP 1.1 additions Windows and libmtp use): a session, the device's
// and its storage's facts, the folders and files (objects) in them, each one's facts and properties, reading a file (or a part of
// it), sending one (its facts, then its bytes; a file of 4 GB or more through SendObjectPropList, as Windows sends one), deleting,
// renaming and making folders. The protocol (Responder) is apart from the USB (mtp_usb.cpp), so it runs on a computer too
// (tools/mtp_test.cpp, which plays a computer's side).

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Mtp {

/// What carries the protocol's containers: the bulk endpoints (and the interrupt one, for events, which this doesn't send).
struct Transport {
    virtual ~Transport() = default;
    /// One transfer from the computer (up to `size` bytes): its length, or -1 when the connection is gone.
    virtual long Read(void* to, std::size_t size) = 0;
    /// Bytes to the computer; `end`: the last of a container (a short packet, or a zero-length one, ends it).
    virtual bool Write(const void* from, std::size_t size, bool end) = 0;
};

struct Options {
    std::string root;           // What the card's "/" is to the C library ("sdmc:" on the console; a folder on a computer).
    std::string storage_name;   // ("SD card")
    std::string device_name;    // ("Nintendo Switch 2 (nx2-flow)")
    std::string version;
    std::vector<std::string> hidden;  // (card paths never listed nor reachable: the console's keys)
};

struct Stats {
    std::uint64_t sent{}, received{};
    std::string current;           // "Receiving /nx2-flow/games/x.nsp (1.2 GB of 4.1 GB)"
    bool changed{};                // (a file was sent, renamed or deleted since it was last taken)
};

class Responder {
public:
    Responder(Transport& t, const Options& o);
    /// Answers the computer until it goes away (or `stop` is set).
    void Run(const volatile bool* stop);
    Stats Look();
    Stats TakeChanged();

private:
    struct Impl;
    std::shared_ptr<Impl> impl;
};

/// The USB side, on the console: starts answering on a thread of its own (the port made an MTP device), until Stop.
bool StartUsb(const Options& o, std::string& why);
void StopUsb();
bool UsbRunning();
/// What it is doing, and whether the card was changed since this was last asked (then the library is to be scanned again).
Stats UsbLook(bool take_changed);

} // namespace Mtp
