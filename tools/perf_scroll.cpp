// Focused scrolling performance workload. Explicit invocation only; not a regression test.
#define AINO_IMPLEMENTATION
#include <aino.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    const int count = argc > 1 ? std::max(20, std::atoi(argv[1])) : 2000;
    const int frames = argc > 2 ? std::max(120, std::atoi(argv[2])) : 600;
    const bool virtualized = argc > 3 && std::string(argv[3]) == "virtual";
    const float scroll_step = argc > 4 ? std::max(.125f, float(std::atof(argv[4]))) : 44.f;
    const int title_repeats = argc > 5 ? std::max(0, std::min(64, std::atoi(argv[5]))) : 0;
    aino::WindowConfig cfg{960, 720, "aino scroll performance"};
    aino::Window window(cfg);
    if (!window.ok()) return 2;
    std::vector<std::string> names;
    for (int i = 0; i < count; ++i) {
        names.push_back("Item " + std::to_string(i) + u8" · 配置状态");
        for (int j = 0; j < title_repeats; ++j)
            names.back() += u8" · 保留完整项目名称与配置说明";
    }
    int index = 0;
    double fill_us = 0, text_us = 0;
    auto draw = [&](aino::Ui& ui) {
        ui.clear(aino::Color::hex(0xF5F5F7));
        const aino::Rect view(28, 80, ui.width() - 56, ui.height() - 108);
        const float offset = std::fmod(float(index) * scroll_step, float(count) * 76 - view.h);
        ui.impl->input.mouse = {-100, -100};
        ui.scroll_to_index(view, 0, 76, count);
        // Use the production scroll clip and identity path, at fractional offsets.
        ui.impl->flags[ui.impl->widget_id("scroll", view)] = offset;
        auto scroll = ui.scroll(view, float(count) * 76);
        const int first = virtualized ? std::max(0, int(scroll.offset / 76)) : 0;
        const int last = virtualized ? std::min(count, int((scroll.offset + view.h) / 76) + 1) : count;
        for (int i = first; i < last; ++i) {
            const aino::Rect row(view.x, view.y + i * 76.f - scroll.offset, view.w, 70);
            ui.fill_rect(row, ui.theme().control_bg, 12);
            ui.fill_rect({row.x + 14, row.y + 20, 28, 28}, ui.theme().tint.scaled_alpha(.16f), 7);
            ui.system_icon(aino::SystemIcon::Settings, {row.x + 20, row.y + 26, 16, 16}, ui.theme().tint);
            ui.label(names[size_t(i)], {row.x + 54, row.y + 10, row.w - 100, 24}, aino::Style().font(15).left());
            ui.label(u8"保留清晰度、圆角、文字和交互效果", {row.x + 54, row.y + 38, row.w - 100, 20},
                     aino::Style().font(11).left().color(ui.theme().label2));
        }
        scroll.close();
        ui.label("Scrolling", {28, 18, 500, 40}, aino::Style().font(26).bold().left());
    };
    for (; index < 30; ++index) { window.poll(); window.render(draw); }
    window.ui().impl->prof_on = true;
    auto cpu_time = [] {
#ifdef AINO_PLATFORM_WINDOWS
        FILETIME c{}, e{}, k{}, u{};
        GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
        ULARGE_INTEGER kernel{}, user{};
        kernel.LowPart = k.dwLowDateTime; kernel.HighPart = k.dwHighDateTime;
        user.LowPart = u.dwLowDateTime; user.HighPart = u.dwHighDateTime;
        return double(kernel.QuadPart + user.QuadPart) / 10000;
#else
        return double(std::clock()) * 1000 / CLOCKS_PER_SEC;
#endif
    };
    const double cpu0 = cpu_time();
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < frames; ++i, ++index) {
        window.ui().impl->pf_fill_us = window.ui().impl->pf_text_us = 0;
        window.render(draw);
        fill_us += window.ui().impl->pf_fill_us;
        text_us += window.ui().impl->pf_text_us;
    }
    const double cpu = cpu_time() - cpu0;
    const double wall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("{\"rows\":%d,\"frames\":%d,\"virtual\":%s,\"dpi\":%.3f,\"cpu_ms_frame\":%.5f,"
                "\"wall_ms_frame\":%.5f,\"fill_us_frame\":%.2f,\"text_us_frame\":%.2f}\n",
                count, frames, virtualized ? "true" : "false", window.dpi_scale(), cpu / frames,
                wall / frames, fill_us / frames, text_us / frames);
}
