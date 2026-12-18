// SPDX-License-Identifier: GPL-2.0-or-later
//
// nx2-flow's stand-in for the homebrew menu (experimental).
//
// The homebrew loader runs sdmc:/hbmenu.nro whenever a program ends without naming another one to run next. A
// plugin's program (an emulator) knows nothing of nx2-flow, so quitting it led to the homebrew menu. This program
// takes hbmenu.nro's place (the homebrew menu itself is moved to sdmc:/nx2-flow/hbmenu.nro) and runs at once one of:
//
// - the menu named in sdmc:/nx2-flow/return.txt, when nx2-flow left one there as it started a plugin's program (the
//   file is removed first, so it is taken once only; one older than a few hours is from a session the console was
//   turned off in, and it is only removed);
// - otherwise the homebrew menu, as before.
//
// It draws nothing. With no homebrew menu where it should be it tries nx2-flow, so that the console is never left
// with no menu at all.

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include <switch.h>

#define MARK "sdmc:/nx2-flow/return.txt"
#define REAL_MENU "sdmc:/nx2-flow/hbmenu.nro"
#ifdef __SWITCH2__
#define NX2_FLOW "sdmc:/switch/nx2-flow/nx2-flow.nro"
#else
#define NX2_FLOW "sdmc:/switch/nxflow/nxflow.nro" // (the Switch 1's menu: nxflow, with its game loader)
#endif
#define NX2_FLOW_OLD "sdmc:/switch/nx2-flow/nx2-flow.nro"
#define MARK_HOURS 6

static int IsNro(const char* path) {
    struct stat st;
    const size_t n = strlen(path);
    return strncmp(path, "sdmc:/", 6) == 0 && n > 4 && strcmp(path + n - 4, ".nro") == 0 && stat(path, &st) == 0 &&
           S_ISREG(st.st_mode);
}

// The menu to go back to, from the mark nx2-flow left: "" when there is none (or it is stale, or names no program).
// The mark is the menu's path, then on a line of its own the time it was left, as time() gave it: compared with time()
// here, on the same clock. (The file's own date isn't: the card's dates are the local time, time() isn't.) A mark of an
// older nx2-flow has no time: the file's date is taken then, with a day's leeway for the time zone.
static void ReadMark(char* out, size_t size) {
    out[0] = '\0';
    struct stat st;
    if (stat(MARK, &st) != 0) {
        return;
    }
    char text[640] = {0};
    FILE* f = fopen(MARK, "rb");
    if (f) {
        const size_t n = fread(text, 1, sizeof text - 1, f);
        fclose(f);
        text[n] = '\0';
    }
    remove(MARK);
    const size_t line = strcspn(text, "\r\n");
    snprintf(out, size, "%.*s", (int)line, text);
    long long left = 0;
    const char* rest = text + line;
    while (*rest == '\r' || *rest == '\n') {
        ++rest;
    }
    const int timed = sscanf(rest, "%lld", &left) == 1 && left > 0;
    const long long now = (long long)time(NULL);
    const long long age = now - (timed ? left : (long long)st.st_mtime);
    const long long most = timed ? MARK_HOURS * 3600LL : (MARK_HOURS + 24) * 3600LL;
    if (age > most || age < -most || !IsNro(out)) {
        out[0] = '\0';
    }
}

// Nothing to run: said on screen until a button is pressed (with no next program the loader would only run this again).
static void SayNoMenu(void) {
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    printf("\n  nx2-flow's stand-in for the homebrew menu\n\n");
    printf("  The homebrew menu isn't at " REAL_MENU ",\n  and nx2-flow isn't at " NX2_FLOW ".\n\n");
    printf("  Put hbmenu.nro back at sdmc:/hbmenu.nro from a PC.\n\n  Press any button to close.\n");
    consoleUpdate(NULL);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad)) {
            break;
        }
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    char back[512];
    ReadMark(back, sizeof back);
    const char* next = back[0]             ? back
                       : IsNro(REAL_MENU)    ? REAL_MENU
                       : IsNro(NX2_FLOW)     ? NX2_FLOW
                       : IsNro(NX2_FLOW_OLD) ? NX2_FLOW_OLD
                                             : NULL;
    if (next) {
        char args[600];
        snprintf(args, sizeof args, "\"%s\"", next);
        envSetNextLoad(next, args);
    } else {
        SayNoMenu();
    }
    return 0;
}
