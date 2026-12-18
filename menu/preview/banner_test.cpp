// The banner's icon of a disc image on the computer: `banner_test <folder> <file> <out.pam>` writes a PAM picture (RGBA) of
// eight of its frames side by side, along its animation (the first alone when it is still).
#include <algorithm>
#include <chrono>
#include <cmath>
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
    if (argc > 4 && std::string{argv[4]} == "banner") {
        // (its banner, as the launch screen shows it: four frames along it one below another, and how long a frame takes)
        const std::shared_ptr<Banner::Moving> banner = Banner::DiscBanner(std::string{"/"} + argv[2], {}, 608, why);
        if (!banner) {
            std::printf("no banner: %s\n", why.c_str());
            return 1;
        }
        const int frames = banner->Frames(), shown = 4;
        std::vector<std::uint32_t> all, px;
        int w = 0, h = 0;
        if (banner->Soft()) {
            // (a 3DS game's, drawn by the CPU alone: its frames drawn here, along its loop, and timed; each the best of three, as
            // the computer does other things too; the fastest of them and the slowest too, as a frame's cost changes with what
            // is on screen)
            const int timed = 24;
            double total = 0, fastest = 1e9, slowest = 0;
            for (int k = 0; k < timed; ++k) {
                double best = 1e9;
                for (int again = 0; again < 3; ++again) {
                    const auto t0 = std::chrono::steady_clock::now();
                    banner->DrawNow(frames * k / timed, px, w, h);
                    best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                }
                total += best, fastest = std::min(fastest, best), slowest = std::max(slowest, best);
            }
            for (int k = 0; k < shown; ++k) {
                banner->DrawNow(frames * k / shown + 30, px, w, h);
                all.insert(all.end(), px.begin(), px.end());
            }
            std::FILE* f = std::fopen(argv[3], "wb");
            std::fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", w, h * shown);
            for (const std::uint32_t q : all) {
                const unsigned char c[4] = {static_cast<unsigned char>(q), static_cast<unsigned char>(q >> 8),
                                            static_cast<unsigned char>(q >> 16), static_cast<unsigned char>(q >> 24)};
                std::fwrite(c, 1, 4, f);
            }
            std::fclose(f);
            std::printf("3D banner %dx%d, %d frames (%.1f s at 60 a second), %.2f ms a frame (%.2f to %.2f)\n", w, h, frames,
                        frames / 60.0, total / timed, fastest, slowest);
            return 0;
        }
        const auto t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < shown; ++k) {
            banner->DrawFrame(frames * k / shown + 30, px, w, h);
            all.insert(all.end(), px.begin(), px.end());
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / shown;
        std::FILE* f = std::fopen(argv[3], "wb");
        std::fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", w, h * shown);
        for (const std::uint32_t q : all) {
            const unsigned char c[4] = {static_cast<unsigned char>(q), static_cast<unsigned char>(q >> 8),
                                        static_cast<unsigned char>(q >> 16), static_cast<unsigned char>(q >> 24)};
            std::fwrite(c, 1, 4, f);
        }
        std::fclose(f);
        std::printf("banner %dx%d, %d frames, %.1f ms a frame\n", w, h, frames, ms);
        // (its pieces, as the GPU is given them, drawn here as it would: the same picture as the CPU's, near enough)
        std::vector<std::vector<std::uint32_t>> tex(static_cast<std::size_t>(banner->Textures()));
        std::vector<int> tw(tex.size()), th(tex.size());
        for (std::size_t k = 0; k < tex.size(); ++k) {
            banner->Texture(static_cast<int>(k), tex[k], tw[k], th[k]);
        }
        int worst = 0;
        long off = 0;
        for (int k = 0; k < shown; ++k) {
            const int frame = frames * k / shown + 30;
            std::vector<Banner::Piece> pieces;
            banner->Pieces(frame, pieces);
            std::vector<float> canvas(static_cast<std::size_t>(w) * h * 4, 0.0f);
            for (const Banner::Piece& pc : pieces) {
                const float ox = pc.xy[0] * w, oy = pc.xy[1] * h;
                const float ux = pc.xy[2] * w - ox, uy = pc.xy[3] * h - oy, vx = pc.xy[4] * w - ox, vy = pc.xy[5] * h - oy;
                const float det = ux * vy - uy * vx;
                if (std::abs(det) < 1e-6f) {
                    continue;
                }
                for (int y = 0; y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        const float px_ = x + 0.5f - ox, py_ = y + 0.5f - oy;
                        const float u = (px_ * vy - py_ * vx) / det, v = (ux * py_ - uy * px_) / det;
                        if (u < 0 || u >= 1 || v < 0 || v >= 1) {
                            continue;
                        }
                        const float w00 = (1 - u) * (1 - v), w10 = u * (1 - v), w01 = (1 - u) * v, w11 = u * v;
                        float tx[4] = {1, 1, 1, 1};
                        if (pc.texture >= 0) {
                            const std::size_t ti = static_cast<std::size_t>(pc.texture);
                            const float s = w00 * pc.st[0] + w10 * pc.st[2] + w01 * pc.st[4] + w11 * pc.st[6];
                            const float tt = w00 * pc.st[1] + w10 * pc.st[3] + w01 * pc.st[5] + w11 * pc.st[7];
                            const auto wrap = [](int i, int n, int mode) {
                                if (mode == 1) return ((i % n) + n) % n;
                                if (mode == 2) { const int r = ((i % (2 * n)) + 2 * n) % (2 * n); return r >= n ? 2 * n - 1 - r : r; }
                                return std::clamp(i, 0, n - 1);
                            };
                            const int ix = wrap(static_cast<int>(std::floor(s * tw[ti])), tw[ti], pc.wrap_s);
                            const int iy = wrap(static_cast<int>(std::floor(tt * th[ti])), th[ti], pc.wrap_t);
                            const std::uint32_t q = tex[ti][static_cast<std::size_t>(iy) * tw[ti] + ix];
                            for (int i = 0; i < 4; ++i) tx[i] = ((q >> (8 * i)) & 0xFF) / 255.0f;
                        }
                        float out[4];
                        for (int i = 0; i < 4; ++i) {
                            const float col = w00 * pc.colors[i] + w10 * pc.colors[4 + i] + w01 * pc.colors[8 + i] + w11 * pc.colors[12 + i];
                            out[i] = std::clamp(pc.black[i] + (pc.white[i] - pc.black[i]) * tx[i], 0.0f, 1.0f) * col;
                        }
                        float* d = &canvas[(static_cast<std::size_t>(y) * w + x) * 4];
                        for (int i = 0; i < 3; ++i) d[i] = out[i] * out[3] + d[i] * (1 - out[3]);
                        d[3] = out[3] + d[3] * (1 - out[3]);
                    }
                }
            }
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const float* d = &canvas[(static_cast<std::size_t>(y) * w + x) * 4];
                    const std::uint32_t q = all[static_cast<std::size_t>(k) * w * h + static_cast<std::size_t>(y) * w + x];
                    const float a = d[3];
                    for (int i = 0; i < 4; ++i) {
                        const float mine = i == 3 ? a : (a > 0 ? d[i] / a : 0);
                        const int diff = std::abs(static_cast<int>(std::lround(std::clamp(mine, 0.0f, 1.0f) * 255)) - static_cast<int>((q >> (8 * i)) & 0xFF));
                        if ((q >> 24) > 8 || i == 3) {
                            worst = std::max(worst, diff);
                            off += diff > 24;
                        }
                    }
                }
            }
        }
        std::printf("pieces against the CPU's frames: %ld values off by more than 24 of %ld, the worst %d\n", off,
                    static_cast<long>(w) * h * 4 * shown, worst);
        return 0;
    }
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
