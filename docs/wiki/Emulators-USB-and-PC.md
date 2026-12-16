# USB drives and PCs in your emulator (for developers)

> [!CAUTION]
> **Experimental.** This is how nx2-flow and Toronja read games from a USB drive or from a PC on the local network, on a
> Switch 2 with kaiHEN and on a Switch. It has been tried on few consoles. The plugin keys at the end (`usb`, `pc`,
> `pc_arguments`, `{pc}`) are **not in a release of nx2-flow yet**: they come with a later version.

nx2-flow can list the games kept on a USB drive or on a PC and start an emulator with one of them, as it does with the SD
card's. It doesn't copy the game anywhere, so the emulator must read the drive or the PC itself. This page is for the authors
of emulators and other NROs: what to add so that your program reads them, and how to tell nx2-flow that it can.

The short version:

1. Add two **read-only devices** to the C library: `ums0:` (a USB drive) and `pc:` (a PC). After that your program opens
   games there with `fopen`, `fread`, `fseeko`, `stat` and `opendir`, as it does on `sdmc:`. Nothing else of it changes.
2. On a **Switch 2**, read the drive with nx2-flow's `usbms` (libusbhsfs doesn't work there); on a **Switch**, libusbhsfs
   already mounts `ums0:`.
3. For a PC, speak **NXN1**, a small TCP protocol: the [companion](Companion-app.md) serves it.
4. Accept `--pc <address:port>` for one run, and add `usb`, `pc` and `pc_arguments` to your [plugin](https://github.com/Olmectron/nx2-flow/blob/main/docs/plugins.md).

All the code below is nx2-flow's own, under **GPL-2.0-or-later**, and you may take it into a program whose license allows
that. Toronja (a 3DS emulator) took it this way; it's referred to below where it helps.

## How it fits together

```
nx2-flow (menu)                          your NRO
  finds Game.rvz on the USB drive   -->    started with:  --game "ums0:/wii/Game.rvz"
  or on the PC 192.168.1.20         -->    started with:  --game "pc:/wii/Game.rvz" --pc "192.168.1.20:28380"
                                            ums0: and pc: are its own read-only devices:
                                            fopen("ums0:/wii/Game.rvz", "rb") just works
```

The menu ends before your program starts: it can't serve your program the files. Whatever reads the drive or the PC has to
be inside your program.

## 1. Read-only devices

newlib (devkitPro's C library) lets a program add devices of its own with `AddDevice` and a `devoptab_t`: a table of
`open`, `read`, `seek`, `close`, `stat`, `diropen`, `dirnext`, `dirclose` functions. Give each source (the USB drive, the PC)
one device, implement only the reading ones, and have every writing one fail with `EROFS`.

A source needs five operations; this is the interface Toronja puts under both of its devices:

```cpp
// Paths start at the source's root: "/", "/wii/Game.rvz". Each returns 0 or an errno value.
// Several threads may call at once (the emulator's, its menu's): the source keeps its own lock.
class ReadOnlySource {
public:
    virtual int Stat(const std::string& path, bool& is_dir, std::uint64_t& size) = 0;
    virtual int Open(const std::string& path, void*& handle, std::uint64_t& size) = 0;
    virtual int Read(void* handle, std::uint64_t offset, void* out, std::size_t size) = 0;
    virtual void Close(void* handle) = 0;
    virtual int List(const std::string& path, std::vector<ReadOnlyEntry>& out) = 0;
};
```

Two things make a real difference:

- **Read ahead.** Emulators make many small reads. Keep a few pieces of each open file in memory, read when first needed:
  Toronja keeps 4 pieces of 256 KiB, and hands a read of a whole piece or more to the source as it is. Over the network this
  is the difference between playable and not.
- **Plain paths.** Make the part after the colon absolute and clean before using it (`ums0:/a//b/./c/` is `/a/b/c`, `pc:` is
  `/`).

## 2. A USB drive

### On a Switch: libusbhsfs

[libusbhsfs](https://github.com/DarkMatterCore/libusbhsfs) (ISC) mounts a drive's FAT32 or exFAT partition as `ums0:` for
the C library, with nothing more to write. Use it read-only.

### On a Switch 2: nx2-flow's usbms

libusbhsfs doesn't know the Switch 2's form of the USB host service (`usb:hs`): it never finds a drive there. nx2-flow has
a reader of its own, from the USB build of the nx2 fork of kaiHEN:
[`menu/source/usb/`](https://github.com/Olmectron/nx2-flow/tree/main/menu/source/usb).

| File | What it is |
|---|---|
| `usbms_hs.c`, `usbms_hs.h` | `usb:hs` in its Switch 2 form, for one mass-storage drive. |
| `usbms.c`, `usbms.h` | SCSI over Bulk-Only Transport, the partition (whole disk, MBR or GPT), FatFs, and a small file API. |
| `fatfs/`, `ffconf.h` | FatFs R0.16 by ChaN, unchanged, set **read-only** (FAT32 and exFAT). No write command is ever sent to the drive. |

It's plain C over libnx (or libounce), so it builds in any NRO. Using it:

```c
#include "usbms.h"

static Result open_usb_hs(Service *out) { return smGetService(out, "usb:hs"); }

// once, at start (on a thread of its own if you don't want to wait)
if (usbms_open(open_usb_hs, NULL, 4000) == 0 &&   // waits up to 4 s for a drive to be offered
    usbms_attach(0x1000, 4) == 0 &&               // 4 KiB x 4: the transfer form known to work on Switch 2
    usbms_mount() == 0) {
    // usbms_list("/wii", each, context);          a folder's entries
    // UsbmsImage *g = usbms_image_open("/wii/Game.rvz", &size);
    // usbms_image_read(g, offset, buffer, length); usbms_image_close(g);
}
// usbms_changed(): 1 when a drive was put in or taken out since the last call (it never waits)
// at the end: usbms_close();
```

`usbms_image_*` reads a file or a folder of parts named `00`, `01`, ... as one file: games kept in parts on a FAT32 drive
work too. Each function takes one lock, so several threads may use it.

Wrap it as the device `ums0:`. That is the name libusbhsfs gives the first drive on a Switch, so a path saved on one console
works on the other.

### Rules for usb:hs

- **One session per process.** The console gives a process one `usb:hs` session, and the homebrew loader runs each program
  in the same process. nx2-flow lets its drive, its PC connection and its sockets go before it starts your program. Open yours once and close it **on the way out**, or whatever runs after your program (nx2-flow again) can't
  read the drive. `smGetService` answering `0x615` means something else in the process holds it.
- **A drive is offered a moment after the session opens**: ask for a few seconds before saying there is none (usbms_open's
  `wait_ms`; Toronja asks for 4 s).
- **Keep to 4 KiB x 4.** Larger transfer forms (up to 64 KiB x 4) are faster with some drives, but are still experiments on
  the Switch 2, and a failed transfer leaves the session refusing more until it is opened again.
- **Limits:** one drive, FAT32 or exFAT, 2 TiB at most (READ CAPACITY(10)).

## 3. A PC on the local network: NXN1

The PC runs the [nx2-flow companion](Companion-app.md)'s **Serve games** page (Windows, macOS, Linux), or
`tools/net_image_server.py` of the nx2 fork of kaiHEN. Both serve one folder, read-only, to local addresses only, on
**TCP port 28380**.

### The protocol

Everything is little endian. One request, one reply, on one TCP connection.

| | Bytes | Fields |
|---|---|---|
| Request | 24 | `"NXN1"`, u32 operation, u64 offset, u32 size, u32 0. For Open and List, `size` bytes of a path follow. |
| Reply | 16 | `"NXN1"`, u32 status, u64 size. Then `size` bytes of data. |

| Operation | What it does |
|---|---|
| **Open** (1) | The path (from the served folder's root: `/wii/Game.rvz`) becomes this connection's **one** open file; the reply's size is its length. A folder of parts `00`, `01`, ... opens as one file. |
| **Read** (2) | `size` bytes at `offset` of the open file; the reply's size is how many follow. At most **1 MiB** a read. |
| **List** (3) | A folder: the reply's data is text, one line an entry, `D name` for a folder or `F size name` for a file (a folder of parts is listed as a file). |

Status: 0 done, 1 bad request, 2 not found, 3 read error. A path is at most 0x300 bytes.

The menu's own client is [`menu/source/pc_switch.cpp`](https://github.com/Olmectron/nx2-flow/blob/main/menu/source/pc_switch.cpp),
under 400 lines.

### Finding the PC

When nx2-flow starts your program for a PC's game, it gives the PC's address: `--pc "192.168.1.20:28380"`. Use it **for
that run only**: don't save it over the user's own setting.

To find a PC by yourself, send the 5 bytes `NXN1?` by UDP to port 28380, to `255.255.255.255` and to your own network's
broadcast address (the console's address with 255 at the end). A serving PC answers `NXN1!` followed by its port as a u16;
its address is where the answer came from. Ask three times, waiting about 600 ms for answers each time.

### A client that holds up

What nx2-flow, its game loader and Toronja learned:

- **Local addresses only**: 10/8, 172.16/12, 192.168/16. Refuse any other.
- **Connect without blocking**, with a timeout of about 3 s, so that a PC that isn't there costs seconds and not a minute.
- **Try again.** Under kaiHEN a first `connect` can fail where the second works: try a few times, a moment apart.
- Set `SO_RCVTIMEO` and `SO_SNDTIMEO` (8 to 10 s) and `TCP_NODELAY`.
- **Larger receive buffers** help: the game loader starts sockets with `tcp_rx_buf_size = 0x40000` and
  `tcp_rx_buf_max_size = 0x200000` in its `SocketInitConfig`.
- **Read in pieces of 256 KiB**, with the read-ahead of [section 1](#1-read-only-devices).
- **One connection, one lock.** The PC keeps one open file per connection: a read of another file opens it again first.
  When a connection breaks, drop it, connect again, open the file again and repeat the read.
- **Say it once.** When the PC stops answering, tell the user once, not at every read, and don't make the library's
  look-ups wait for it again for a few seconds.
- Start the sockets **once** in your program, and end them (`socketExit`) before it ends.

Over a network cable a game reads at tens of MB/s. Wi-Fi works, more slowly; a long loading screen there is the network,
not your code.

## 4. Telling nx2-flow: the plugin

A [plugin](https://github.com/Olmectron/nx2-flow/blob/main/docs/plugins.md) is a small text file,
`/nx2-flow/plugins/<id>.ini`, that tells the menu where your program's games are and how to start it. Three keys say that
your program reads a USB drive and a PC (in a later version of nx2-flow):

| Key | What it says |
|---|---|
| `usb` | How your program names a USB drive's root: `ums0:`. A game found on the drive starts with `{path}` under it (`ums0:/wii/Game.rvz`). Without it, the menu doesn't list your games on a drive. |
| `pc` | The same for a PC's folders: `pc:`. |
| `pc_arguments` | Arguments added for a PC's game only. `{pc}` is the PC's `address:port`: `--pc "{pc}"`. |

Your games' folders can then be on the drive or the PC too (`usb:/...` and `pc:/...` in `folders`), or the user picks them
in a view's folders. Toronja's plugin:

```ini
name = Nintendo 3DS
nro = /switch/toronja/toronja.nro
folders = /switch/toronja/roms
folders_from = /switch/toronja/config/config.ini|Switch/roms_dir
extensions = 3ds|cci|cxi|3dsx
arguments = --game "{path}"
usb = ums0:
pc = pc:
pc_arguments = --pc "{pc}"
read = 3ds
covers = 3ds
icon = banner
case = 3ds
```

## Checklist

- [ ] `ums0:` and `pc:` are devices of your program, and your games open there with the C library's own calls.
- [ ] `--game "ums0:/..."` and `--game "pc:/..."` start a game, as `--game "sdmc:/..."` does.
- [ ] `--pc "<address:port>"` sets the PC for that run only.
- [ ] At start, a USB drive is waited for a few seconds before it's called missing.
- [ ] A missing drive or a PC that doesn't answer gives a message, never a crash.
- [ ] `usb:hs` and the sockets are let go before your program ends, so that nx2-flow can use them again.
- [ ] Nothing is ever written to the drive or the PC.
- [ ] Your plugin has `usb`, `pc` and `pc_arguments`.

## Questions

Open an [issue](https://github.com/Olmectron/nx2-flow/issues) on nx2-flow, with your program's name and what it logs.
