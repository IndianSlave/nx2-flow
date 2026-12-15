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
#define NX2_FLOW "sdmc:/switch/nx2-flow/nx2-flow.nro"
#define MARK_HOURS 6

static int IsNro(const char* path) {
    struct stat st;
    const size_t n = strlen(path);
    return strncmp(path, "sdmc:/", 6) == 0 && n > 4 && strcmp(path + n - 4, ".nro") == 0 && stat(path, &st) == 0 &&
           S_ISREG(st.st_mode);
}

// The menu to go back to, from the mark nx2-flow left: "" when there is none (or it is stale, or names no program).
static void ReadMark(char* out, size_t size) {
    out[0] = '\0';
    struct stat st;
    if (stat(MARK, &st) != 0) {
        return;
    }
    FILE* f = fopen(MARK, "rb");
    if (f) {
        const size_t n = fread(out, 1, size - 1, f);
        fclose(f);
        out[n] = '\0';
        out[strcspn(out, "\r\n")] = '\0';
    }
    remove(MARK);
    const time_t now = time(NULL);
    if (now > st.st_mtime + MARK_HOURS * 3600 || !IsNro(out)) {
        out[0] = '\0';
    }
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    char back[512];
    ReadMark(back, sizeof back);
    const char* next = back[0] ? back : IsNro(REAL_MENU) ? REAL_MENU : IsNro(NX2_FLOW) ? NX2_FLOW : NULL;
    if (next) {
        char args[600];
        snprintf(args, sizeof args, "\"%s\"", next);
        envSetNextLoad(next, args);
    }
    return 0;
}
