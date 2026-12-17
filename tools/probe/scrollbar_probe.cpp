// 滚动条交互检查：
//   · 按下滑块拖动 → 按比例改偏移（不是"每像素 1 像素"那种假拖动）
//   · 点轨道 → 滑块中心跳到点击处
//   · 拖动中鼠标离开视口（甚至移出窗口）→ 仍然跟随，直到松手
//   · 松手后不再跟随
//   · 内容没有溢出时不响应（没有滑块就没有拖动）
//   · 两端夹紧，不会滚过头
//
// 全部离屏（自建 DIB），直接写 impl->input 驱动，秒级完成。
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"

#include <windows.h>
#include <cmath>
#include <cstdio>
#include <functional>

int g_pass = 0, g_fail = 0;

static void check(bool ok, const char* what, const std::string& detail = std::string()) {
    if (ok) { ++g_pass; }
    else    { ++g_fail; std::printf("  [FAIL] %s  %s\n", what, detail.c_str()); }
}

struct Surface {
    HBITMAP bmp = nullptr;
    HDC dc = nullptr;
    void* bits = nullptr;
    aino::detail::Canvas cv;
    int w = 0, h = 0;

    Surface(int W, int H) : w(W), h(H) {
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = W;
        bi.bmiHeader.biHeight = -H;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        dc = CreateCompatibleDC(nullptr);
        SelectObject(dc, bmp);
        cv.px = (uint8_t*)bits;
        cv.w = W; cv.h = H; cv.stride = W * 4;
        cv.platform_dc = dc;
    }
    ~Surface() {
        if (dc) DeleteDC(dc);
        if (bmp) DeleteObject(bmp);
    }
    aino::Color at(float x, float y) const {
        const int ix = int(x), iy = int(y);
        if (ix < 0 || iy < 0 || ix >= w || iy >= h) return aino::Color(0, 0, 0, 0);
        const uint8_t* q = cv.px + size_t(iy) * size_t(cv.stride) + size_t(ix) * 4u;
        return aino::Color(q[aino::detail::CH_R], q[aino::detail::CH_G],
                           q[aino::detail::CH_B], q[aino::detail::CH_A]);
    }
};

struct Harness {
    aino::Ui ui;
    aino::detail::GdiTextRenderer tr;
    Surface* surf = nullptr;

    explicit Harness(Surface* s) : surf(s) {
        tr.init(1.0f, std::string(), std::string());
        ui.impl->text = &tr;
        ui.impl->canvas = &surf->cv;
        ui.set_theme(aino::Theme::light());
    }
    ~Harness() { tr.release(); }
};

static const aino::Rect kBox(20.0f, 20.0f, 200.0f, 100.0f);

// 一帧：鼠标状态 + 滚动区（ScrollScope 析构时 end_scroll 里处理交互并画条）
static void frame(aino::Ui& ui, float mx, float my, bool down, bool pressed, bool released,
                  float content_h) {
    ui.begin_frame(260.0f, 160.0f, 1.0f / 60.0f, 1.0f);
    aino::Input& in = ui.impl->input;
    in.down[0] = down;
    in.pressed[0] = pressed;
    in.released[0] = released;
    in.mouse = aino::Vec2(mx, my);
    {
        auto sc = ui.scroll(kBox, content_h);
        (void)sc;
    }
    ui.end_frame();
}

int main() {
    Surface surf(260, 160);
    {
        Harness h(&surf);
        auto& ui = h.ui;
        int requests = 0;
        ui.impl->request_repaint = [&] { ++requests; };
        ui.begin_frame(260, 160, 1.0f / 60.0f, 1.0f);
        {
            auto scroll = ui.scroll(kBox, 400);
            scroll.to(80);
        }
        ui.end_frame();
        check(requests == 1, "滚动条淡出不额外请求立即重绘");
        check(ui.impl->repaint_timeout_ms() > 0 && ui.impl->repaint_timeout_ms() <= 17,
              "滚动条淡出使用定时帧");

        requests = 0;
        ui.begin_frame(260, 160, 1.0f / 60.0f, 1.0f);
        ui.request_frame_in(0.005f);
        {
            auto scroll = ui.scroll(kBox, 400);
        }
        ui.end_frame();
        check(requests == 0 && ui.impl->repaint_timeout_ms() <= 5,
              "滚动条定时帧不覆盖更早的重绘请求");
    }
    {
        const auto tiny = aino::detail::scrollbar_geom({0, 0, 100, 12}, 0, 300);
        check(tiny.thumb.h <= 12 && tiny.thumb.y >= 0 && tiny.thumb.bottom() <= 12,
              "tiny viewport keeps its scrollbar thumb inside its bounds");
        Harness h(&surf);
        auto& ui = h.ui;
        float offset = 0;
        ui.begin_frame(260, 160, .016f, 1);
        ui.impl->input.mouse = {kBox.right() - 4, kBox.bottom() - 5};
        ui.impl->input.pressed[0] = ui.impl->input.down[0] = true;
        aino::detail::interact(ui.impl, 990, kBox, true);
        aino::detail::scrollbar_interact(ui.impl, 991, kBox, 300, offset);
        check(ui.impl->active == 990 && offset == 0, "scrollbar does not steal a press already owned by a child");
        ui.end_frame();
        ui.impl->active = 0;
        ui.begin_frame(260, 160, .016f, 1);
        ui.impl->input.pressed[0] = true;
        ui.push_clip({0, 0, 10, 10});
        const bool hot = aino::detail::scrollbar_interact(ui.impl, 991, kBox, 300, offset);
        ui.pop_clip();
        check(!hot && ui.impl->active == 0 && offset == 0, "clipped scrollbar cannot hover or capture a press");
        ui.end_frame();
    }

    // ---------------------------------------------------------------- 基础几何
    {
        Harness h(&surf);
        aino::Ui& ui = h.ui;
        const float content = 400.0f;                    // max_off = 300
        const auto g = aino::detail::scrollbar_geom(kBox, 0.0f, content - kBox.h);
        check(std::fabs(g.travel - (kBox.h - g.thumb.h)) < 0.01f, "S0 几何：travel = 视口高 - 滑块高",
              "thumb=" + std::to_string(g.thumb.h) + " travel=" + std::to_string(g.travel));
        // macOS 的 overlay 滚动条视觉宽 7px（圆头），热区给到 15px —— 细条的
        // 视觉是给人看的，热区才是点得中的尺寸。旧的 3px 是 Windows/浏览器那种
        // 常驻细线。
        check(g.thumb.w >= 6.0f && g.thumb.w <= 7.5f && g.track.w >= 10.0f,
              "S1 视觉 7px / 热区 15px（细条也要点得中）");
        check(std::fabs(g.thumb.y - kBox.y) < 0.01f, "S2 offset=0 时滑块贴顶");

        // 滑块中心（一开始在顶端）
        const float thumb_cy = g.thumb.cy();
        const float thumb_grab = thumb_cy - g.thumb.y;   // 约 thumb.h/2

        // ------------------------------------------------------------ 拖动
        frame(ui, kBox.right() - 4.0f, thumb_cy, true, true, false, content);
        check(std::fabs(ui.scroll_offset(kBox)) < 0.5f, "S3 按下滑块不跳变");

        const float y2 = kBox.y + thumb_grab + g.travel * 0.5f;   // 拖到一半
        frame(ui, kBox.right() - 4.0f, y2, true, false, false, content);
        const float half = ui.scroll_offset(kBox);
        check(std::fabs(half - (content - kBox.h) * 0.5f) < 2.5f, "S4 拖到行程一半 → 偏移一半",
              "off=" + std::to_string(half));

        // 拖出视口下沿：仍然跟随，并且夹在 max_offset
        frame(ui, kBox.right() - 4.0f, kBox.bottom() + 200.0f, true, false, false, content);
        check(std::fabs(ui.scroll_offset(kBox) - (content - kBox.h)) < 0.5f,
              "S5 拖到视口外仍跟随，并夹在 max_offset");
        check(ui.impl->active != 0, "S6 拖动期间 active 被滚动条占住（下层控件抢不走）");

        // 松手
        frame(ui, kBox.right() - 4.0f, kBox.bottom() + 200.0f, false, false, true, content);
        const float after_release = ui.scroll_offset(kBox);
        check(ui.impl->active == 0, "S7 松手后释放 active");
        frame(ui, kBox.right() - 4.0f, kBox.y + 5.0f, false, false, false, content);
        check(std::fabs(ui.scroll_offset(kBox) - after_release) < 0.01f, "S8 松手后再移动鼠标不再滚动");

        // ------------------------------------------------------------ 点轨道
        ui.scroll_to_index(kBox, 0, 1.0f, 1);            // 回顶部
        frame(ui, kBox.right() - 4.0f, kBox.y, false, false, false, content);
        const float ty = kBox.y + kBox.h * 0.8f;         // 轨道下方（滑块只有顶端一小段）
        frame(ui, kBox.right() - 4.0f, ty, true, true, false, content);
        const float hit = ui.scroll_offset(kBox);
        check(hit > (content - kBox.h) * 0.6f, "S9 点轨道下方 → 滑块跳到点击处",
              "off=" + std::to_string(hit));
        frame(ui, kBox.right() - 4.0f, ty, false, false, true, content);
        frame(ui, kBox.right() - 4.0f, ty + 1.0f, false, false, false, content);
        check(std::fabs(ui.scroll_offset(kBox) - hit) < 0.5f, "S10 点轨道后松手不回弹");
    }

    // ---------------------------------------------------------------- 虚拟列表与整行按钮
    {
        Harness h(&surf);
        auto& ui = h.ui;
        int selected = -1, first_drawn = -1, drawn = 0;
        auto list_frame = [&](float y, bool down, bool pressed, bool released, bool low_level = false, float x = 0) {
            ui.begin_frame(260, 160, 1.f / 60, 1);
            ui.impl->input.mouse = {x > 0 ? x : kBox.right() - 4, y};
            ui.impl->input.down[0] = down;
            ui.impl->input.pressed[0] = pressed;
            ui.impl->input.released[0] = released;
            first_drawn = -1;
            drawn = 0;
            auto row = [&](int i, const aino::Rect& r) {
                if (first_drawn < 0) first_drawn = i;
                ++drawn;
                if (ui.button("row " + std::to_string(i), r)) selected = i;
            };
            if (low_level) {
                int first = 0, last = -1;
                const float offset = ui.scroll_visible(kBox, 10000, 20, &first, &last);
                ui.push_clip(kBox);
                for (int i = first; i <= last; ++i)
                    row(i, {kBox.x, kBox.y + i * 20.f - offset, kBox.w, 20});
                ui.pop_clip();
                ui.scroll_bar(kBox, 200000);
            } else {
                ui.scroll(kBox, 10000, 20, row);
            }
            ui.end_frame();
        };
        for (bool low_level : {false, true}) {
            selected = -1;
            ui.scroll_to_index(kBox, 0, 20, 10000);
            list_frame(kBox.y + 14, true, true, false, low_level);
            check(ui.impl->active == aino::detail::scrollbar_slot(ui.impl->widget_id("scroll", kBox), "scrollgrab"),
                  "virtual scrollbar captures before full-width row buttons");
            list_frame(kBox.y + 50, true, false, false, low_level);
            check(first_drawn > 4000 && first_drawn < 6000 && drawn <= 6,
                  "drag updates virtual row range in the same frame and preserves virtualization");
            list_frame(kBox.bottom() + 40, true, false, false, low_level);
            check(first_drawn == 9995, "virtual scrollbar drag outside reaches final row");
            list_frame(kBox.bottom() + 40, false, false, true, low_level);
            check(ui.impl->active == 0 && selected == -1, "scrollbar release does not select a row");
            ui.scroll_to_index(kBox, 0, 20, 10000);
            list_frame(kBox.y + 80, true, true, false, low_level);
            check(first_drawn > 8000, "virtual scrollbar track click takes priority over row buttons");
            list_frame(kBox.y + 80, false, false, true, low_level);
            ui.scroll_to_index(kBox, 0, 20, 10000);
            list_frame(kBox.y + 50, true, true, false, low_level, kBox.x + 30);
            list_frame(kBox.y + 50, false, false, true, low_level, kBox.x + 30);
            check(selected == 2, "row body remains clickable outside the scrollbar track");
        }
    }

    // ---------------------------------------------------------------- 无溢出 / 边界
    {
        Harness h(&surf);
        aino::Ui& ui = h.ui;
        // 内容比视口矮：没有滑块，右侧点击不许改变任何东西
        frame(ui, kBox.right() - 4.0f, kBox.y + 50.0f, true, true, false, 60.0f);
        frame(ui, kBox.right() - 4.0f, kBox.y + 90.0f, true, false, false, 60.0f);
        check(std::fabs(ui.scroll_offset(kBox)) < 0.01f, "S11 内容没有溢出时滚动条不响应");
        check(ui.impl->active == 0, "S12 没有溢出时不会抢 active");

        // 拖到顶端：夹在 0
        const float content = 400.0f;
        const auto g = aino::detail::scrollbar_geom(kBox, 0.0f, content - kBox.h);
        frame(ui, kBox.right() - 4.0f, g.thumb.cy(), true, true, false, content);
        frame(ui, kBox.right() - 4.0f, kBox.y - 300.0f, true, false, false, content);
        check(std::fabs(ui.scroll_offset(kBox)) < 0.5f, "S13 拖出视口上沿 → 夹在 0");

        // 滚轮仍然能用（别把旧通道弄坏）
        frame(ui, kBox.cx(), kBox.cy(), false, false, false, content);
        ui.begin_frame(260.0f, 160.0f, 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(kBox.cx(), kBox.cy());
        ui.impl->input.wheel = -2.0f;                    // 向下滚
        { auto sc = ui.scroll(kBox, content); (void)sc; }
        ui.end_frame();
        check(ui.scroll_offset(kBox) > 1.0f, "S14 滚轮通道仍然有效",
              "off=" + std::to_string(ui.scroll_offset(kBox)));
    }

    auto same_rgb = [](const aino::Color& a, const aino::Color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    };

    // ---------------------------------------------------------------- textarea 内建滚动条
    {
        Surface wide(520, 260);
        Harness h(&wide);
        auto& ui = h.ui;
        const aino::Rect box(20, 20, 300, 120);
        std::string text;
        for (int i = 0; i < 40; ++i) {
            if (i) text += '\n';
            text += "line " + std::to_string(i);
        }
        const uint64_t id = ui.impl->widget_id("textarea", box, 0, 417);
        const auto draw = [&] { return ui.textarea(&text, box, aino::Style().id(417).font(14)); };
        auto frame = [&](float mx, float my, bool down, bool pressed, bool released, float wheel = 0.0f) {
            ui.begin_frame(520.0f, 260.0f, 1.0f / 60.0f, 1.0f);
            auto& in = ui.impl->input;
            in.mouse = {mx, my};
            in.down[0] = down;
            in.pressed[0] = pressed;
            in.released[0] = released;
            in.wheel = wheel;
            const bool changed = draw();
            ui.end_frame();
            return changed;
        };
        const float lh = ui.line_height(14.0f);
        const float view_h = box.h - 16.0f;
        const float max_off = std::max(0.0f, lh * 40.0f - view_h);
        const float inset = std::min(ui.theme().radius, box.h * 0.25f);
        const aino::Rect bar_box(box.x, box.y + inset, box.w, box.h - inset * 2.0f);
        const float& offset = ui.impl->flags[id * 89u + 1u];
        const uint64_t grab_slot = aino::detail::scrollbar_slot(id, "scrollgrab");

        frame(box.cx(), box.cy(), false, false, false);
        const aino::Color bg_at_bar = wide.at(bar_box.right() - 6.0f, bar_box.cy());
        frame(box.cx(), box.cy(), false, false, false, -3.0f);
        check(max_off > 0.0f && offset > 0.0f && offset <= max_off,
              "S15 textarea 溢出时滚轮滚动内建偏移", "off=" + std::to_string(offset));
        check(ui.impl->repaint_timeout_ms() > 0 && ui.impl->repaint_timeout_ms() <= 17,
              "S16 textarea 滚动条淡出使用定时帧");
        const auto g0 = aino::detail::scrollbar_geom(bar_box, offset, max_off);
        check(!same_rgb(wide.at(g0.thumb.cx(), g0.thumb.cy()), bg_at_bar),
              "S17 textarea 滚动后画出 overlay 滑块",
              "thumb.cy=" + std::to_string(g0.thumb.cy()));
        check(ui.impl->active == 0, "S18 textarea 滚轮滚动不占用指针捕获");

        frame(60.0f, 45.0f, true, true, false);
        frame(60.0f, 45.0f, false, false, true);
        const int caret_at_click = ui.impl->caret;
        check(ui.impl->focus_id == id && caret_at_click > 0,
              "S19 textarea 正文点击仍可聚焦并定位 caret");

        const auto g = aino::detail::scrollbar_geom(bar_box, offset, max_off);
        const float grab = g.thumb.cy() - g.thumb.y;
        const float before_press = offset;
        check(!frame(g.thumb.cx(), g.thumb.cy(), true, true, false),
              "S20 按下滑块不修改文本");
        check(std::fabs(offset - before_press) < 0.05f && ui.impl->focus_id == id
                  && ui.impl->caret == caret_at_click,
              "S21 按下滑块不改 caret、不抢文本焦点");
        check(ui.impl->active == grab_slot, "S22 textarea 滑块先于正文抢占本次按下");
        const float half_y = bar_box.y + grab + g.travel * 0.5f;
        frame(g.thumb.cx(), half_y, true, false, false);
        check(std::fabs(offset - max_off * 0.5f) < 2.5f,
              "S23 拖动 textarea 滑块到行程一半 → 偏移一半", "off=" + std::to_string(offset));
        check(ui.impl->caret == caret_at_click && ui.impl->focus_id == id,
              "S24 拖动滑块过程中 caret 与焦点不变");
        frame(g.thumb.cx(), bar_box.bottom() + 80.0f, true, false, false);
        check(std::fabs(offset - max_off) < 0.5f, "S25 拖出 textarea 下沿 → 夹到最大偏移");
        frame(g.thumb.cx(), bar_box.bottom() + 80.0f, false, false, true);
        check(ui.impl->active == 0 && ui.impl->caret == caret_at_click,
              "S26 松开 textarea 滑块后释放捕获且不改 caret");

        // 拖回顶部，再点击轨道下方：滑块应中心跳到点击处，正文不受影响。
        auto gtop = aino::detail::scrollbar_geom(bar_box, offset, max_off);
        frame(gtop.thumb.cx(), gtop.thumb.cy(), true, true, false);
        frame(gtop.thumb.cx(), bar_box.y - 60.0f, true, false, false);
        frame(gtop.thumb.cx(), bar_box.y - 60.0f, false, false, true);
        check(offset < 0.5f, "S27 将滑块拖回顶部");
        const float ty = bar_box.y + bar_box.h * 0.8f;
        const int caret_before_track = ui.impl->caret;
        frame(bar_box.right() - 4.0f, ty, true, true, false);
        check(offset > max_off * 0.6f, "S28 点击 textarea 轨道下方 → 滑块跳到点击处",
              "off=" + std::to_string(offset));
        check(ui.impl->active == grab_slot && ui.impl->caret == caret_before_track
                  && ui.impl->focus_id == id,
              "S29 点击轨道不改 caret、不抢焦点，捕获属于滚动条");
        frame(bar_box.right() - 4.0f, ty, false, false, true);

        // 停手 0.9 秒后淡出；之后仅悬停轨道也应重新出现滑块。
        for (int i = 0; i < 64; ++i) frame(box.cx(), box.cy(), false, false, false);
        const auto gh = aino::detail::scrollbar_geom(bar_box, offset, max_off);
        check(same_rgb(wide.at(gh.thumb.cx(), gh.thumb.cy()), bg_at_bar),
              "S30 textarea 滚动条停手后淡出");
        frame(bar_box.right() - 4.0f, bar_box.cy(), false, false, false);
        check(!same_rgb(wide.at(gh.thumb.cx(), gh.thumb.cy()), bg_at_bar),
              "S31 悬停轨道即显示 textarea 滑块");
    }

    // ---------------------------------------------------------------- textarea 不新增 Tab 停靠点
    {
        Surface sf(420, 260);
        Harness h(&sf);
        auto& ui = h.ui;
        std::string text;
        for (int i = 0; i < 30; ++i) text += "line\n";
        const aino::Rect area(20, 20, 300, 100), after(20, 150, 120, 30);
        const uint64_t area_id = ui.impl->widget_id("textarea", area, 0, 513);
        const uint64_t after_id = ui.impl->widget_id("button", after, aino::detail::hash_string("After"));
        auto draw = [&] {
            ui.textarea(&text, area, aino::Style().id(513));
            ui.button("After", after);
        };
        auto key = [&](int k, bool shift) {
            ui.begin_frame(420.0f, 260.0f, 1.0f / 60.0f, 1.0f);
            ui.impl->input.key_pressed[k] = true;
            if (k == aino::KEY_TAB) ui.impl->input.key_shift[k] = shift;
            draw();
            ui.end_frame();
        };
        auto focused = [&](uint64_t id) {
            return ui.focused_id() == reinterpret_cast<void*>(uintptr_t(id));
        };
        const std::string original = text;
        key(aino::KEY_TAB, false);
        check(focused(area_id), "S32 溢出 textarea 仍是首个 Tab 停靠点");
        key(aino::KEY_TAB, false);
        check(focused(after_id) && text == original,
              "S33 溢出 textarea 的 Tab 直接离开，不额外停在滚动条上");
        key(aino::KEY_TAB, true);
        check(focused(area_id) && text == original, "S34 Shift+Tab 回到溢出 textarea");
    }

    // ---------------------------------------------------------------- 未溢出 / 禁用
    {
        Surface sf(360, 220);
        Harness h(&sf);
        auto& ui = h.ui;
        const aino::Rect box(20, 20, 280, 100);
        std::string short_text = "one\ntwo";
        const uint64_t sid = ui.impl->widget_id("textarea", box, 0, 601);
        auto sframe = [&](float mx, float my, bool down, bool pressed, bool released, float wheel) {
            ui.begin_frame(360.0f, 220.0f, 1.0f / 60.0f, 1.0f);
            auto& in = ui.impl->input;
            in = aino::Input{};
            in.mouse = {mx, my};
            in.down[0] = down;
            in.pressed[0] = pressed;
            in.released[0] = released;
            in.wheel = wheel;
            ui.textarea(&short_text, box, aino::Style().id(601));
            ui.end_frame();
        };
        sframe(box.right() - 4.0f, box.cy(), false, false, false, -3.0f);
        sframe(box.right() - 4.0f, box.y + 30.0f, true, true, false, 0.0f);
        check(ui.impl->active == sid && ui.impl->flags[sid * 89u + 1u] == 0.0f,
              "S35 未溢出时右侧仍是正文命中，不产生滚动条拖动");
        sframe(box.right() - 4.0f, box.y + 30.0f, false, false, true, 0.0f);
        check(ui.impl->caret > 0, "S36 未溢出时右侧点击照常定位 caret");

        std::string long_value;
        for (int i = 0; i < 30; ++i) long_value += "line\n";
        const uint64_t did = ui.impl->widget_id("textarea", box, 0, 602);
        auto dframe = [&](float mx, float my, bool down, bool pressed, bool released, float wheel) {
            ui.begin_frame(360.0f, 220.0f, 1.0f / 60.0f, 1.0f);
            auto& in = ui.impl->input;
            in = aino::Input{};
            in.mouse = {mx, my};
            in.down[0] = down;
            in.pressed[0] = pressed;
            in.released[0] = released;
            in.wheel = wheel;
            ui.textarea(&long_value, box, aino::Style().id(602).off());
            ui.end_frame();
        };
        dframe(box.cx(), box.cy(), false, false, false, -3.0f);
        dframe(box.right() - 4.0f, box.cy(), true, true, false, 0.0f);
        check(ui.impl->active == 0 && ui.impl->flags[did * 89u + 1u] == 0.0f,
              "S37 禁用 textarea 不响应滚轮或滚动条");
    }

    // ---------------------------------------------------------------- textarea 选区让出滚动条槽位
    {
        Surface sf(380, 240);
        Harness h(&sf);
        auto& ui = h.ui;
        const aino::Rect box(20, 20, 300, 120);
        std::string value;
        for (int i = 0; i < 10; ++i) {
            for (int k = 0; k < 60; ++k) value += 'W';
            value += '\n';
        }
        const uint64_t id = ui.impl->widget_id("textarea", box, 0, 733);
        auto frame = [&](float mx, float my, bool down, bool pressed, bool released,
                         int key = 0, bool ctrl = false) {
            ui.begin_frame(380.0f, 240.0f, 1.0f / 60.0f, 1.0f);
            auto& in = ui.impl->input;
            in = aino::Input{};
            in.mouse = {mx, my};
            in.down[0] = down;
            in.pressed[0] = pressed;
            in.released[0] = released;
            if (key) {
                in.key_pressed[key] = true;
                in.key_down[key] = true;
                if (ctrl) { in.key_ctrl[key] = true; in.key_down[aino::KEY_CTRL] = true; }
            }
            ui.textarea(&value, box, aino::Style().id(733));
            ui.end_frame();
        };
        const float lh = ui.line_height(ui.theme().font_size);
        const float gx = box.right() - 5.0f;
        const float gy = box.y + 8.0f + lh * 0.5f;
        frame(box.cx(), box.cy(), false, false, false);
        const aino::Color bg = sf.at(gx, gy);
        frame(60.0f, 40.0f, true, true, false);
        frame(60.0f, 40.0f, false, false, true);
        check(ui.impl->focus_id == id, "S38 textarea 聚焦以测试全选");
        frame(box.cx(), box.cy(), false, false, false, 'A', true);
        check(ui.impl->caret > 0 && ui.impl->sel_anchor >= 0, "S39 textarea Ctrl+A 建立选区");
        for (int i = 0; i < 70; ++i) frame(box.cx(), box.cy(), false, false, false);
        check(same_rgb(sf.at(gx, gy), bg), "S40 选区不画进 textarea 滚动条槽位");
    }

    // ---------------------------------------------------------------- textarea 与外层滚动区的滚轮归属
    {
        Surface sf(420, 280);
        Harness h(&sf);
        auto& ui = h.ui;
        const aino::Rect outer(10, 10, 380, 240), edit(40, 40, 300, 120);
        std::string value;
        for (int i = 0; i < 30; ++i) value += "edit line\n";
        const uint64_t id = ui.impl->widget_id("textarea", edit, 0, 811);
        auto frame = [&](float mx, float my, float wheel) {
            ui.begin_frame(420.0f, 280.0f, 1.0f / 60.0f, 1.0f);
            auto& in = ui.impl->input;
            in = aino::Input{};
            in.mouse = {mx, my};
            in.wheel = wheel;
            {
                auto sc = ui.scroll(outer, 900.0f);
                ui.textarea(&value, edit, aino::Style().id(811));
            }
            ui.end_frame();
        };
        frame(edit.cx(), edit.cy(), 0.0f);
        frame(edit.cx(), edit.cy(), 0.0f);
        const float outer_before = ui.scroll_offset(outer);
        frame(edit.cx(), edit.cy(), -3.0f);
        check(ui.impl->flags[id * 89u + 1u] > 0.0f && ui.scroll_offset(outer) == outer_before,
              "S41 溢出 textarea 在内层消费滚轮，外层滚动区让路");
    }

    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    std::printf("[scrollbar] verdict: %s\n", g_fail == 0 ? "PASS" : "FAIL");
    return g_fail == 0 ? 0 : 1;
}
