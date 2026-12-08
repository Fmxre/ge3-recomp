// See ge3_display.h. GOD EATER 3 keeps its screen setup in a struct in its data, main+0x1e6d248 (made by the compiler,
// filled as the game starts at main+0xe95d40): at +0x20 the screen, 1920x1080, then a float, 0.8333333 (5/6), then
// 1.0, and more 1920x1080 pairs. The 3D scene's targets are the screen times that float: 1600x900 (found with the
// [res probe] of 2026-12-08: every 1600x900 texture, viewport and scissor, and the data searched for 1920,1080 and
// 0.8333 next to each other, here and in a copy the game makes later at main+0x8134034). The game only puts its own
// value over it when a start-up setting (*(main+0x47ac430)+0x34, a height in lines) is above 0, which it isn't in the
// retail game: so writing the float before the game starts sets the scene's resolution.
//
// The screen's shape (Settings → Screen → Aspect ratio, experimental): the struct has three 1920x1080 pairs, at +0x20
// (the screen the scene's size and the camera follow), +0x30 and +0x4c (copied as the game's window size at
// main+0xe96b70). All three take the chosen shape: wider ones keep the 1920 width and lose lines (21:9: 1920x824; the
// game's window textures are 1920x1080 at most), narrower ones keep the 1080 lines (4:3: 1440x1080), in steps of 8.
// How the HUD fits the new shape is the game's own doing.
//
// Chosen with a file in the data folder (Settings): ge3_res_1080 (1920x1080, the screen's own) or _1440 (2560x1440,
// more than the screen: sharper, much more GPU work) make the targets that big; otherwise they're the game's own
// 1600x900, and the lower ones (ge3_res_240 .. _810) are a share of them the game draws at, changed live
// (nnsdk/game_speed.cpp, ge3_scene_scale). The targets' size goes to the runtime in NIER_GE3_ESCENA. The words around
// it are checked first: another version of the game gets nothing.
#include "loader/ge3_display.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "nnsdk/ini.h"

namespace ge3_display {
namespace {

constexpr uint8_t kBuild[8] = {0xC0, 0xF1, 0x44, 0xF5, 0x13, 0x9F, 0x54, 0x2E};
constexpr size_t kScreen = 0x1e6d268;  // {1920, 1080, scale, 1.0}
constexpr uint32_t kExpected[4] = {1920, 1080, 0x3F555555u, 0x3F800000u};

struct Choice {
    const char* file;
    float scale;
};
constexpr Choice kChoices[] = {
    {"ge3_res_1080", 1.0f},
    {"ge3_res_1440", 4.0f / 3.0f},
};

// The pairs, as offsets from kScreen
constexpr size_t kPairs[] = {0x0, 0x10, 0x2c};

double chosen_shape() {
    if (nnsdk::ini::on("aspect_4_3")) return 4.0 / 3.0;
    if (nnsdk::ini::on("aspect_16_10")) return 16.0 / 10.0;
    if (nnsdk::ini::on("aspect_21_9")) return 21.0 / 9.0;
    if (nnsdk::ini::on("aspect_stretch")) {
        int w = 0, h = 0;
        if (const char* s = getenv("NIER_PANTALLA")) sscanf(s, "%d %d", &w, &h);
        if (w > 0 && h > 0) return double(std::max(w, h)) / std::min(w, h);  // (the game starts in landscape)
    }
    return 0;
}

void set_shape(Module& main) {
    const double shape = chosen_shape();
    if (shape <= 0 || std::fabs(shape - 16.0 / 9.0) < 0.01) return;
    if (kScreen + 0x34 > main.size) return;
    for (size_t p : kPairs) {
        const auto* pair = reinterpret_cast<const uint32_t*>(main.base + kScreen + p);
        if (pair[0] != 1920 || pair[1] != 1080) {
            printf("[aspect] main+%#zx isn't 1920x1080 (%ux%u): the shape isn't touched\n", kScreen + p, pair[0], pair[1]);
            return;
        }
    }
    int w = 1920, h = 1080;
    if (shape > 16.0 / 9.0) h = std::max(360, static_cast<int>(std::lround(1920 / shape / 8)) * 8);
    else w = std::max(640, static_cast<int>(std::lround(1080 * shape / 8)) * 8);
    for (size_t p : kPairs) {
        auto* pair = reinterpret_cast<uint32_t*>(main.base + kScreen + p);
        pair[0] = static_cast<uint32_t>(w), pair[1] = static_cast<uint32_t>(h);
    }
    printf("[aspect] GOD EATER 3: the screen at %dx%d (%.3f:1, experimental)\n", w, h, shape);
}

}  // namespace

void configure(Module& main) {
    if (memcmp(main.build_id, kBuild, sizeof kBuild) != 0) return;
    set_shape(main);
    const Choice* chosen = nullptr;
    for (const Choice& c : kChoices)
        if (nnsdk::ini::on(c.file)) chosen = &c;
    if (kScreen + 16 > main.size) return;
    auto* at = reinterpret_cast<uint32_t*>(main.base + kScreen);
    char size[32];
    if (!chosen) {
        snprintf(size, sizeof size, "%d %d", static_cast<int>(at[0] * 5 / 6), static_cast<int>(at[1] * 5 / 6));
        setenv("NIER_GE3_ESCENA", size, 1);
        printf("[resolution] GOD EATER 3: the targets at the game's own %s (x0.8333)\n", size);
        return;
    }
    if (memcmp(&at[2], &kExpected[2], 8) != 0) {
        printf("[resolution] main+%#zx isn't {.., .., 0.8333, 1.0} (%u %u %08x %08x): not touched\n", kScreen, at[0],
               at[1], at[2], at[3]);
        snprintf(size, sizeof size, "%d %d", static_cast<int>(at[0] * 5 / 6), static_cast<int>(at[1] * 5 / 6));
        setenv("NIER_GE3_ESCENA", size, 1);
        return;
    }
    memcpy(&at[2], &chosen->scale, 4);
    snprintf(size, sizeof size, "%d %d", static_cast<int>(at[0] * chosen->scale + 0.01f),
             static_cast<int>(at[1] * chosen->scale + 0.01f));
    setenv("NIER_GE3_ESCENA", size, 1);
    printf("[resolution] GOD EATER 3: the scene at %dx%d (x%.4f of %ux%u, %s)\n",
           static_cast<int>(at[0] * chosen->scale + 0.01f), static_cast<int>(at[1] * chosen->scale + 0.01f), chosen->scale,
           at[0], at[1], chosen->file);
}

}  // namespace ge3_display
