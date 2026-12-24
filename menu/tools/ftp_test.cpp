// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's FTP server (source/ftp.cpp) on a computer, serving a folder in place of the card, to try it with any FTP program:
//   g++ -std=gnu++20 -O2 -pthread -Isource tools/ftp_test.cpp source/ftp.cpp -o out/ftp_test
//   out/ftp_test <folder> [port] [user] [password]     (Ctrl+C ends it)
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "ftp.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("ftp_test <folder> [port] [user] [password]\n");
        return 1;
    }
    Ftp::Options o;
    o.root = argv[1];
    o.port = argc > 2 ? std::atoi(argv[2]) : Ftp::kDefaultPort;
    o.user = argc > 3 ? argv[3] : "nx2";
    o.password = argc > 4 ? argv[4] : "";
    Ftp::Start(o);
    std::size_t shown = 0;
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const Ftp::State s = Ftp::Look();
        for (; shown < s.lines.size(); ++shown) {
            std::printf("%s\n", s.lines[shown].c_str());
            std::fflush(stdout);
        }
        if (s.lines.size() < shown) {
            shown = s.lines.size();  // (the screen keeps the last nine)
        }
    }
}
