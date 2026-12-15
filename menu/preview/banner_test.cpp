// The banner's icon of a disc image on the computer: `banner_test <folder> <file> <out.pam>` writes a PAM picture (RGBA) of
// eight of its frames side by side, along its animation (the first alone when it is still).
#include <cstdio>

#include "banner.h"
#include "library.h"

int main(int argc, char** argv) {
    if (argc < 4) {
        std::printf("banner_test <folder> <file> <out.pam>\n");
        return 2;
    }
    Flow::SetCardRoot(argv[1]);
    std::string why;
    const std::shared_ptr<Flow::AnimatedIcon> icon = Banner::DiscIcon(std::string{"/"} + argv[2], {}, why);
    if (!icon) {
        std::printf("no icon: %s\n", why.c_str());
        return 1;
    }
    const int frames = icon->Frames(), shown = frames > 0 ? 8 : 1;
    std::vector<std::vector<std::uint32_t>> pictures(static_cast<std::size_t>(shown));
    int side = 0;
    for (int k = 0; k < shown; ++k) {
        icon->Draw(frames * k / shown, pictures[static_cast<std::size_t>(k)], side);
    }
    std::FILE* f = std::fopen(argv[3], "wb");
    std::fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", side * shown, side);
    for (int y = 0; y < side; ++y) {
        for (int k = 0; k < shown; ++k) {
            for (int x = 0; x < side; ++x) {
                const std::uint32_t p = pictures[static_cast<std::size_t>(k)][static_cast<std::size_t>(y) * side + x];
                const unsigned char c[4] = {static_cast<unsigned char>(p), static_cast<unsigned char>(p >> 8),
                                            static_cast<unsigned char>(p >> 16), static_cast<unsigned char>(p >> 24)};
                std::fwrite(c, 1, 4, f);
            }
        }
    }
    std::fclose(f);
    std::printf("icon %dx%d, %d frames\n", side, side, frames);
    return 0;
}
