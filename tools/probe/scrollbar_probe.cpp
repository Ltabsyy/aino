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

    // ---------------------------------------------------------------- textarea 内建滚动条
    {
        Surface wide(360, 180);
        Harness h(&wide);
        auto& ui = h.ui;
        const aino::Rect box(20, 20, 300, 120);
        std::string text;
        for (int i = 0; i < 40; ++i) {
            if (i) text += '\n';
            text += "line " + std::to_string(i);
        }
        const uint64_t id = ui.impl->widget_id("textarea", box, 0, 377);
        auto draw = [&] { return ui.textarea(&text, box, aino::Style().id(377).font(14)); };
        auto frame = [&](float mx, float my, bool down, bool pressed, bool released, float wheel = 0.0f) {
            ui.begin_frame(360, 180, 1.0f / 60.0f, 1.0f);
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
        const float& offset = ui.impl->flags[id * 89u + 1u];
        const float lh = ui.line_height(14.0f);
        const float max_off = std::max(0.0f, lh * 40.0f - (box.h - 16.0f));
        const float inset = std::min(ui.theme().radius, box.h * 0.25f);
        const aino::Rect bar_box(box.x, box.y + inset, box.w, box.h - inset * 2.0f);
        frame(box.cx(), box.cy(), false, false, false);
        const aino::Color bg_at_bar = wide.at(bar_box.right() - 6.0f, bar_box.cy());
        frame(box.cx(), box.cy(), false, false, false, -3.0f);
        check(max_off > 0.0f && offset > 0.0f && offset <= max_off,
              "S15 textarea 溢出时滚轮滚动内建偏移", "off=" + std::to_string(offset));
        const auto thumb = aino::detail::scrollbar_geom(bar_box, offset, max_off).thumb;
        const aino::Color on_thumb = wide.at(thumb.cx(), thumb.cy());
        check(on_thumb.r != bg_at_bar.r || on_thumb.g != bg_at_bar.g || on_thumb.b != bg_at_bar.b,
              "S16 textarea 滚动后画出 overlay 滑块", "thumb=" + std::to_string(thumb.cy()));
        check(ui.impl->active == 0, "S17 textarea 滚轮滚动不占用指针捕获");

        // 焦点与 caret 先在文本正文里建立，再从滑块开始拖到行程一半。
        frame(60.0f, 45.0f, true, true, false);
        frame(60.0f, 45.0f, false, false, true);
        const int caret_at_click = ui.impl->caret;
        check(ui.impl->focus_id == id && caret_at_click > 0, "S18 textarea 正文点击仍可聚焦并定位 caret");
        const auto g = aino::detail::scrollbar_geom(bar_box, offset, max_off);
        const float grab = g.thumb.cy() - g.thumb.y;
        const float before_press = offset;
        check(!frame(g.thumb.cx(), g.thumb.cy(), true, true, false),
              "S19 按下滑块不修改文本");
        check(std::fabs(offset - before_press) < 0.05f && ui.impl->focus_id == id
                  && ui.impl->caret == caret_at_click,
              "S20 按下滑块不改 caret、不抢文本焦点");
        check(ui.impl->active == aino::detail::scrollbar_slot(id, "scrollgrab"),
              "S21 textarea 滑块抢占本次按下");
        const float half_y = bar_box.y + grab + g.travel * 0.5f;
        frame(g.thumb.cx(), half_y, true, false, false);
        check(std::fabs(offset - max_off * 0.5f) < 2.5f, "S22 拖动 textarea 滑块到行程一半 → 偏移一半",
              "off=" + std::to_string(offset) + " want=" + std::to_string(max_off * 0.5f));
        check(ui.impl->caret == caret_at_click && ui.impl->focus_id == id,
              "S23 拖动滑块过程中 caret 与焦点不变");
        frame(g.thumb.cx(), half_y, false, false, true);
        check(ui.impl->active == 0, "S24 松开 textarea 滑块后释放捕获");

        // 鼠标已压在滚动条上时，滚轮仍由 textarea 自己处理。
        const float before_wheel = offset;
        frame(g.thumb.cx(), half_y, false, false, false, 1.0f);
        check(offset < before_wheel, "S25 指针位于 textarea 滚动条上时滚轮仍生效");
    }

    // ---------------------------------------------------------------- textarea 嵌在外层滚动区
    {
        Surface nested(480, 360);
        Harness h(&nested);
        auto& ui = h.ui;
        const aino::Rect outer(10, 10, 460, 340);
        const aino::Rect box(50, 60, 280, 130);
        std::string text;
        for (int i = 0; i < 80; ++i) {
            if (i) text += '\n';
            text += "nested line " + std::to_string(i);
        }
        const uint64_t id = ui.impl->widget_id("textarea", box, 0, 378);
        auto frame = [&](float mx, float my, float wheel) {
            ui.impl->input = aino::Input{};
            ui.impl->input.mouse = {mx, my};
            ui.impl->input.wheel = wheel;
            ui.begin_frame(480, 360, 1.0f / 60.0f, 1.0f);
            auto sc = ui.scroll(outer, 1600.0f);
            const float outer_off = sc.offset;
            ui.textarea(&text, box, aino::Style().id(378).font(14));
            ui.end_frame();
            return outer_off;
        };
        const float& inner = ui.impl->flags[id * 89u + 1u];
        frame(box.cx(), box.cy(), 0.0f);                    // 收集本帧的嵌套滚动区
        for (int i = 0; i < 2; ++i)
            frame(box.cx(), box.cy(), -2.0f);               // 指针在 textarea 里
        check(inner > 0.0f, "S26 嵌套时 textarea 自己滚",
              "inner=" + std::to_string(inner));
        check(frame(box.cx(), box.cy(), 0.0f) == 0.0f,
              "S27 指针在 textarea 里滚轮时外层内容区不动");

        const float inner_before = inner;
        float outer_off = 0.0f;
        for (int i = 0; i < 2; ++i)
            outer_off = frame(400.0f, 300.0f, -2.0f);       // 指针移到外层空白处
        check(outer_off > 0.0f && inner == inner_before,
              "S28 指针在外层空白处时只滚外层，textarea 不动",
              "outer=" + std::to_string(outer_off) + " inner=" + std::to_string(inner));

        // 不再溢出时不能继续替外层截走滚轮。
        text = "short\ntext";
        const float outer_before_short = frame(box.cx(), box.cy(), 0.0f);
        outer_off = frame(box.cx(), box.cy(), -2.0f);
        check(inner == 0.0f && outer_off > outer_before_short,
              "S29 textarea 内容不再溢出后，滚轮重新交给外层",
              "outer=" + std::to_string(outer_before_short) + "->" + std::to_string(outer_off));
    }

    std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
    std::printf("[scrollbar] verdict: %s\n", g_fail == 0 ? "PASS" : "FAIL");
    return g_fail == 0 ? 0 : 1;
}
