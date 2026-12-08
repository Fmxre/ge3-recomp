// See ge3_display.h. GOD EATER 3 keeps its screen setup in a struct in its data, main+0x1e6d248 (made by the compiler,
// filled as the game starts at main+0xe95d40): at +0x20 the screen, 1920x1080, then a float, 0.8333333 (5/6), then
// 1.0, and more 1920x1080 pairs. The 3D scene's targets are the screen times that float: 1600x900 (found with the
// [res probe] of 2026-12-08: every 1600x900 texture, viewport and scissor, and the data searched for 1920,1080 and
// 0.8333 next to each other, here and in a copy the game makes later at main+0x8134034). The game only puts its own
// value over it when a start-up setting (*(main+0x47ac430)+0x34, a height in lines) is above 0, which it isn't in the
// retail game: so writing the float before the game starts sets the scene's resolution.
//
// Chosen with a file in the data folder (Settings): ge3_res_540 (960x540), _720 (1280x720), _810 (1440x810),
// _1080 (1920x1080, the screen's own) or _1440 (2560x1440, more than the screen: sharper, much more GPU work); none,
// the game's own 1600x900. The words around it are checked first: another version of the game gets nothing.
#include "loader/ge3_display.h"

#include <cstdint>
#include <cstdio>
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
    {"ge3_res_540", 0.5f}, {"ge3_res_720", 2.0f / 3.0f}, {"ge3_res_810", 0.75f},
    {"ge3_res_1080", 1.0f}, {"ge3_res_1440", 4.0f / 3.0f},
};

}  // namespace

void configure(Module& main) {
    if (memcmp(main.build_id, kBuild, sizeof kBuild) != 0) return;
    const Choice* chosen = nullptr;
    for (const Choice& c : kChoices)
        if (nnsdk::ini::on(c.file)) chosen = &c;
    if (!chosen) {
        printf("[resolution] GOD EATER 3: the game's own (1600x900)\n");
        return;
    }
    if (kScreen + 16 > main.size) return;
    auto* at = reinterpret_cast<uint32_t*>(main.base + kScreen);
    if (memcmp(at, kExpected, sizeof kExpected) != 0) {
        printf("[resolution] main+%#zx isn't {1920, 1080, 0.8333, 1.0} (%u %u %08x %08x): not touched\n", kScreen, at[0],
               at[1], at[2], at[3]);
        return;
    }
    memcpy(&at[2], &chosen->scale, 4);
    printf("[resolution] GOD EATER 3: the scene at %dx%d (x%.4f of 1920x1080, %s)\n",
           static_cast<int>(1920 * chosen->scale + 0.01f), static_cast<int>(1080 * chosen->scale + 0.01f), chosen->scale,
           chosen->file);
}

}  // namespace ge3_display
