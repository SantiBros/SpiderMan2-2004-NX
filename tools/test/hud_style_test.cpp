// The HUD styles (src/game/hud_style.cpp) made from the game's texture, for looking at: each written as a PPM over a
// dark background, at 3x, and the DXT3 round trip checked. Built with -DHUD_STYLE_STANDALONE.
//   g++ -O2 -std=c++20 -DHUD_STYLE_STANDALONE -Isrc tools/test/hud_style_test.cpp src/game/hud_style.cpp -o hud_style_test
//   ./hud_style_test I_IGO_GAUGE.dds out_dir
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "game/hud_style.h"

using namespace sm2::hud_style;

static void WritePpm(const std::string& path, const std::vector<uint32_t>& px, int scale) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6 %d %d 255\n", kSize * scale, kSize * scale);
    for (int y = 0; y < kSize * scale; y++)
        for (int x = 0; x < kSize * scale; x++) {
            uint32_t v = px[size_t(y / scale) * kSize + size_t(x / scale)];
            float a = float(v >> 24) / 255.0f;
            // over a dark blue-grey, as the city at night
            unsigned char bg[3] = {20, 22, 30};
            for (int k = 0; k < 3; k++) std::fputc(int(float(v >> (8 * k) & 255) * a + bg[k] * (1 - a) + 0.5f), f);
        }
    std::fclose(f);
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    FILE* f = std::fopen(argv[1], "rb");
    if (!f) return 1;
    std::vector<uint8_t> dds(128 + kTextureBytes);
    if (std::fread(dds.data(), 1, dds.size(), f) != dds.size()) return 1;
    std::fclose(f);
    const uint8_t* blocks = dds.data() + 128;
    std::printf("the game's texture: %s\n", IsGameTexture(blocks, kTextureBytes) ? "yes" : "no");
    std::vector<uint32_t> orig(size_t(kSize) * kSize), out(orig.size()), round(orig.size());
    DecodeDxt3(blocks, kSize, kSize, orig.data());
    std::vector<uint8_t> enc(kTextureBytes);
    const char* names[] = {"original", "game2002", "style2002", "psp2004", "pspstyle2004", "e3", "hd", "hdalt"};
    for (int s = 0; s < kCount; s++) {
        Make(s, orig.data(), out.data());
        EncodeDxt3(out.data(), kSize, kSize, enc.data());
        DecodeDxt3(enc.data(), kSize, kSize, round.data());
        // the colour's error where it is seen (weighted by alpha), and the alpha's
        double err = 0, w = 0, aerr = 0;
        for (size_t i = 0; i < out.size(); i++) {
            double a = double(out[i] >> 24) / 255.0;
            for (int k = 0; k < 3; k++) {
                double d = double(out[i] >> (8 * k) & 255) - double(round[i] >> (8 * k) & 255);
                err += d * d * a;
            }
            w += 3 * a;
            double da = double(out[i] >> 24) - double(round[i] >> 24);
            aerr += da * da;
        }
        std::printf("%-13s DXT3 round trip: colour RMSE %.2f, alpha %.2f\n", names[s], std::sqrt(err / w), std::sqrt(aerr / out.size()));
        WritePpm(std::string(argv[2]) + "/" + names[s] + ".ppm", round, 3);
    }
    // the original encoded again: how close the encoder comes to the game's own blocks
    EncodeDxt3(orig.data(), kSize, kSize, enc.data());
    DecodeDxt3(enc.data(), kSize, kSize, round.data());
    double err = 0, w = 0;
    for (size_t i = 0; i < orig.size(); i++) {
        double a = double(orig[i] >> 24) / 255.0;
        for (int k = 0; k < 3; k++) {
            double d = double(orig[i] >> (8 * k) & 255) - double(round[i] >> (8 * k) & 255);
            err += d * d * a;
        }
        w += 3 * a;
    }
    std::printf("the original re-encoded: colour RMSE %.2f where seen\n", std::sqrt(err / w));
    return 0;
}
