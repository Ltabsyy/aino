// 以整像素对齐的 L 形检查填充、凹角和裁剪，不依赖平台文字后端。
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"

#include <cstdio>
#include <limits>
#include <vector>

int main() {
    constexpr int size = 32;
    std::vector<uint8_t> pixels(size * size * 4, 255);
    aino::detail::Canvas canvas;
    canvas.px = pixels.data();
    canvas.w = canvas.h = size;
    canvas.stride = size * 4;
    aino::Ui ui;
    ui.impl->canvas = &canvas;
    ui.begin_frame(size, size, 1.f / 60, 1);

    aino::Transform offset;
    offset.translate = {5, 6};
    ui.push_clip({7, 4, 18, 20});
    ui.push_transform(offset);
    ui.fill_polygon({{0, 0}, {22, 0}, {22, 6}, {8, 6}, {8, 20}, {0, 20}}, {0, 0, 0});
    ui.pop_transform();
    ui.pop_clip();
    ui.end_frame();

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const bool top = x >= 7 && x < 25 && y >= 6 && y < 12;
            const bool stem = x >= 7 && x < 13 && y >= 12 && y < 24;
            const int expected = top || stem ? 0 : 255;
            const auto* p = &pixels[(y * size + x) * 4];
            if (p[0] != expected || p[1] != expected || p[2] != expected) {
                std::printf("Incorrect polygon fill at (%d, %d)\n", x, y);
                return 1;
            }
        }
    }

    const auto before = pixels;
    ui.begin_frame(size, size, 1.f / 60, 1);
    ui.fill_polygon({{0, 0}, {30, 30}}, {255, 0, 0});
    ui.fill_polygon({{0, 0}, {30, 0}, {0, 30}, {std::numeric_limits<float>::quiet_NaN(), 0}},
                    {255, 0, 0});
    ui.end_frame();
    if (pixels != before) {
        std::puts("Invalid polygon changed the canvas");
        return 1;
    }
    return 0;
}
