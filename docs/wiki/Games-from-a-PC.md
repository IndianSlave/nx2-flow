# Games from a PC (network)

> [!CAUTION]
> **HIGHLY EXPERIMENTAL. TRY IT AT YOUR OWN RISK.** This is new in nx2-flow 0.7.0 (a pre-release) and has been tried on
> one console, with one computer, over a network cable. A game started through LayeredFS needs modified kaiHEN files; the
> game loader (from 0.8.0) needs none. **The authors take no
> responsibility for any damage or loss** (console, SD card, computer, saved data, account). Back up your saves first.

> [!IMPORTANT]
> **Use dumps of games you own, made by you.** No game, key or console file is part of this project, and none will be
> provided.

With **Games from: PC (network)**, the shelf lists the game folders that a computer on the same local network serves,
and a game's files are read from the computer as it runs. The games take no room on the SD card.

Two programs do it together:

- On the computer, the **[nx2-flow companion](Companion-app.md)** serves a folder of games: its **Serve games** page.
- On the console, **nx2-flow** lists them and starts them. From 0.8.0 its **game loader** reads them by itself; a start
  through LayeredFS needs the nx2 fork's kaiHEN, which reads them there.

Games from a USB drive work the same way: see [Games from a USB drive](Games-from-a-USB-drive.md).

## ⬇️ What you need

| | |
|---|---|
| nx2-flow | **0.7.0** or later: [the release](https://github.com/Olmectron/nx2-flow/releases/tag/v0.7.0). |
| kaiHEN | For the **game loader** (0.8.0 or later): any. For **LayeredFS**: **the nx2 fork's kaiHEN files, both of them**, in a zip attached to the release. How to put them on the card: [the same as for a USB drive](Games-from-a-USB-drive.md#the-nx2-forks-kaihen-files-needed-for-layeredfs). |
| The companion | **[nx2-flow companion 0.6.0](https://github.com/Olmectron/nx2-flow-companion/releases/tag/v0.6.0)** (a pre-release) or later, on a computer with Windows, macOS or Linux. |
| A network | The console and the computer on the same local network. **A network cable is advised**; Wi-Fi works, with [its risks](#over-wi-fi). A cable can go [straight from the computer to the console](#a-cable-straight-to-the-console). |
| Games, game loader | **NUP, NSP and XCI files as they are**, or game folders. An NSP or an XCI needs [its keys](Switch-games.md) on the card. |
| Games, LayeredFS | **Game folders** on the computer: each with its `exefs/` and its `romfs.bin`. The companion's **Unpack (LayeredFS)** makes one from a NUP, NSP or XCI, to a folder of the computer. |

> [!NOTE]
> **Without the fork's kaiHEN files every game of a USB drive or a PC starts with the game loader**, whatever its own
> setting says. Before 0.8.0 a drive or a PC couldn't be chosen at all without them.

## 1. On the computer: serve the games

Open the companion and its **Serve games** page.

![The companion's Serve games page](images/companion-serve.png)

1. **The folder**: choose the folder that has your games in it. The page lists the games it finds.
2. **The network the console is on**: tick it. Cabled networks are ticked for you; a wireless one only when there is no
   other.
3. Press **Serve the games**. The first time, Windows asks whether to let the companion through its firewall: allow it on
   private and on public networks (to Windows, a cable straight to the console is a public network).
4. Leave the companion open. It shows the console's reads as they come, and keeps the computer awake while it serves.

What the companion's server does, and doesn't:

- It only reads, and only under the folder you chose. Nothing is written to the computer.
- It only answers addresses of a local network, never the internet's.
- It has no password: **anyone on the networks you ticked can read that folder** while it is served. Serve on networks
  you trust.

## 2. On the console: Games from PC

Open **Settings** (the gear on the shelf), choose the **USB drive and PC** category, turn **PC on the network** on (the
menu also asks this the first time a version with it starts), then press **Right** on **Games from** until it says
**PC (network)**. **Y** anywhere in Settings goes to the next source too.

![Settings: Games from, on PC](images/games-from-pc.png)

*The games in the pictures of this wiki are made up.*

- The console asks the network which computer is serving, and finds it by itself: **PC address** shows it with
  "(found)". Where it doesn't, press **A** on **PC address** and type one of the addresses the companion shows, like
  `192.168.0.67`; typing `auto` leaves it to itself again.
- **PC speed** says how fast the computer served the console, measured as a game reads, and whether it is over the cable
  or Wi-Fi. **A** on it measures again.
- **SD card**, **USB drive** and **PC (network)** are never listed together: the shelf shows one of them.

![Settings: the PC's speed](images/pc-speed.png)

## 3. Start a game

Start it as any other. The first time, its code (`exefs/`, some tens of MB) is copied from the computer to a small
folder on the card, `/nx2-flow/pc/<the game's folder>/`, with its name, icon and options. Its `romfs.bin`, nearly all of
the game, stays on the computer. (A NUP, NSP or XCI file is read where it is: nothing of it is copied.)

**While a game runs, the computer must keep serving.** Don't stop serving, close the companion, let the computer sleep or
unplug the cable: a read that gets no answer in 10 seconds fails, and the game freezes or closes with an error. What
wasn't saved is lost. Saved data itself is kept on the console's side, as for any other game.

## How fast it is

| The PC serves at | Games of the first Switch | Switch 2 games |
|---|---|---|
| Under 10 MB/s | Too slow: minutes at every loading screen, sound and video stop | Too slow |
| 10 to 25 MB/s | They work, with longer loading and pauses in video or music | Not advised |
| 25 to 100 MB/s | As from their own card | Long loading screens and pauses; may freeze or close |
| Over 100 MB/s | As from their own card | Longer loading, a pause now and then |

What was measured, on one console and one computer:

- **Over a network cable straight to the computer: about 50 to 60 MB/s.** A game of the first Switch was played that
  way: 663 MiB read in 3,391 reads at 48 MiB/s on average (50 MB/s), none failed, the slowest taking 63 ms. A test of
  the link alone gave 61 MiB/s (64 MB/s).
- **Over Wi-Fi: not tried on a console yet.** Expect less, and uneven.

So:

- **With the game loader, the game itself has no network** while it is read from a PC (local play, for example): the loader uses
  the one connection the console gives a program. From the SD card or a USB drive it keeps its own.
- **This is for games of the first Switch above all**: at these speeds they load as from their own card.
- **Some Switch 2 games work**, loading slowly; they are made for storage that reads hundreds of MB/s, which no home
  network link to the console gives. Some may not work at all.
- When the link is too slow for the game you start, the menu says so first and asks.

## Over Wi-Fi

It works, and nx2-flow asks before every start over Wi-Fi:

![The question before a start over Wi-Fi](images/pc-wifi-question.png)

- The speed goes up and down. A game may stutter, or freeze while a read waits.
- A signal lost for more than a few seconds makes the game's reads fail: it freezes or closes with an error, and what
  wasn't saved is lost.
- The console is on a network that reaches the internet while it plays. A console that runs homebrew is safest kept off
  the internet.

A cable to the router, or straight to the computer, is the way that is advised.

## A cable straight to the console

A network cable from the computer to the console (or its dock), with nothing else on it, is the fastest and safest
link. But on such a cable nobody gives the console an address, and the console only uses a network that passes its
connection test. The companion does both, at the bottom of its Serve games page (**on Windows only, for now**):

![The companion: a cable straight to the console](images/companion-serve-cable.png)

1. Give the cable's adapter an address by hand, in Windows' Settings > Network > Ethernet > IP assignment > Manual: IPv4
   on, address `192.168.0.67`, mask `255.255.255.0`, gateway and DNS left empty.
2. In the companion, choose that adapter under **A cable straight to the console** and press **Start**. It is needed
   again every time the computer starts.
3. On the console: Settings > Internet > the wired connection, and test it. The companion says the address it gave the
   console.
4. Serve the games as above, with that network ticked.

- The console is then on a network with the computer alone. **It doesn't reach the internet through it**: the companion
  gives it an address and answers its connection test, and nothing more.
- **Never turn on Windows' internet sharing for that cable.**
- It only starts on an adapter set as in step 1 (an address by hand, no gateway): handing out addresses on a network
  that has a router would take that network's devices off the internet.

## When something goes wrong

| What happens | What to do |
|---|---|
| **PC (network)** can't be chosen; a notice about kaiHEN's files (before 0.8.0) | Update nx2-flow, or: the two files of the nx2 fork aren't both on the card, or the console wasn't restarted since. See [the fork's files](Games-from-a-USB-drive.md#the-nx2-forks-kaihen-files-needed-for-layeredfs). |
| "No PC"; "Looking for the PC's games..." finds nothing | The companion isn't serving, the console is on another network, or the firewall refuses it. Type the computer's address in **PC address**; allow the companion in the firewall on private and public networks. |
| The PC is found, with no games | The folder served has no NUP, NSP or XCI file and no game folder (`exefs/` and `romfs.bin` together). |
| A game of the list starts with the game loader though its options say LayeredFS | The nx2 fork's kaiHEN files aren't on the card, or it is a file (NUP, NSP, XCI), which LayeredFS can't read. |
| The game closes or freezes while it loads | A read failed or took too long. `/kaihen/layeredfs/usb-status.txt` on the card says what the last game read from the PC, how fast, and what failed; the companion's log says what it was asked. Use a cable. |
| It stopped working after the computer restarted | Serve the games again; with a cable straight to the console, press **Start** for its network again too. |

Reports are welcome at <https://github.com/Olmectron/nx2-flow/issues>, with `usb-status.txt` and what the companion's
log says. No game file, key or console file in an issue, and no link to one.
