// 分组按钮、复合表单、分页、日期与浮层的行为断言。
//
// 为什么单独写一个探针（而不是把断言塞进 demo）：
//   demo 是给人看的，改了布局就得改断言；探针只管"这个控件点下去到底改没改值"，
//   布局换多少次都不影响。两者分工不同。
//
// 全部离屏（自建 32bpp DIB + 内存 DC），靠直接写 impl->input 驱动，
// 不开窗口、秒级完成。
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

int g_pass = 0, g_fail = 0;

static void check(bool ok, const char* what, const std::string& detail = std::string()) {
    if (ok) { ++g_pass; std::printf("  [ ok ] %s\n", what); }
    else    { ++g_fail; std::printf("  [FAIL] %s  %s\n", what, detail.c_str()); }
}

// ---------------------------------------------------------------- 离屏画布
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
    // 逻辑坐标 → 像素（本探针 scale 恒为 1）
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

// ---------------------------------------------------------------- 帧驱动
// 一次"点击"必须两帧：按下帧 + 松开帧。interact() 的 clicked 只在松开帧成立。
struct Driver {
    aino::Ui& ui;
    int w = 0, h = 0;

    void frame(const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        draw();
        ui.end_frame();
    }
    void idle(const std::function<void()>& draw) { frame(draw); }

    void click(float x, float y, const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x, y);
        ui.impl->input.down[0] = true;
        ui.impl->input.pressed[0] = true;
        draw();
        ui.end_frame();

        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x, y);
        ui.impl->input.down[0] = false;
        ui.impl->input.released[0] = true;
        draw();
        ui.end_frame();
    }

    void right_click(float x, float y, const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x, y);
        ui.impl->input.down[1] = true;
        ui.impl->input.pressed[1] = true;
        draw();
        ui.end_frame();

        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x, y);
        ui.impl->input.down[1] = false;
        ui.impl->input.released[1] = true;
        draw();
        ui.end_frame();
    }

    void move(float x, float y, const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        const auto previous = ui.impl->input.mouse;
        ui.impl->input.mouse = aino::Vec2(x, y);
        ui.impl->input.mouse_delta = aino::Vec2(x - previous.x, y - previous.y);
        draw();
        ui.end_frame();
    }

    // 一帧里塞一段键盘输入
    void type(const std::string& text, const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.text_input = text;
        draw();
        ui.end_frame();
    }

    void key(int k, const std::function<void()>& draw, bool shift = false) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.key_pressed[k] = true;
        ui.impl->input.key_shift[k] = shift;
        draw();
        ui.end_frame();
    }

    // 拖拽：按下 → 移动（保持 down）→ 抬起
    void drag(float x0, float y0, float x1, float y1, const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x0, y0);
        ui.impl->input.down[0] = true;
        ui.impl->input.pressed[0] = true;
        draw();
        ui.end_frame();

        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x1, y1);
        ui.impl->input.down[0] = true;
        draw();
        ui.end_frame();

        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input.mouse = aino::Vec2(x1, y1);
        ui.impl->input.down[0] = false;
        ui.impl->input.released[0] = true;
        draw();
        ui.end_frame();
    }

    // 读"本帧登记了几个延迟绘制"必须在 begin/end 之间（end_frame 会执行并清空）
    int defers(const std::function<void()>& draw) {
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        draw();
        const int n = int(ui.impl->defer.size());
        ui.end_frame();
        return n;
    }
};

using aino::Rect;

// ---------------------------------------------------------------- Keyboard Focus
static void test_keyboard_focus() {
    std::printf("[17] Keyboard Focus\n");
    Surface s(360, 180);
    Harness h(&s);
    Driver d{h.ui, 360, 180};
    aino::Ui& ui = h.ui;

    bool first_activated = false, second_activated = false;
    const Rect first(20.0f, 20.0f, 120.0f, 32.0f);
    const Rect second(20.0f, 64.0f, 120.0f, 32.0f);
    auto draw = [&]() {
        if (ui.button("First", first)) first_activated = true;
        if (ui.button("Second", second)) second_activated = true;
    };
    const uint64_t first_id = aino::detail::make_id("button", first, aino::detail::hash_string("First"));
    const uint64_t second_id = aino::detail::make_id("button", second, aino::detail::hash_string("Second"));

    d.idle(draw);
    d.key(aino::KEY_TAB, draw);
    check(ui.focused_id() == reinterpret_cast<void*>(uintptr_t(first_id)), "Tab 聚焦第一个控件");
    d.key(aino::KEY_ENTER, draw);
    check(first_activated, "Enter 激活当前按钮");
    d.key(aino::KEY_TAB, draw);
    check(ui.focused_id() == reinterpret_cast<void*>(uintptr_t(second_id)), "Tab 按调用顺序前进");
    d.key(aino::KEY_SPACE, draw);
    check(second_activated, "Space 激活当前按钮");
    d.key(aino::KEY_TAB, draw, true);
    check(ui.focused_id() == reinterpret_cast<void*>(uintptr_t(first_id)), "Shift+Tab 反向遍历");
}

static void test_keyboard_focus_indicators() {
    for (bool dark : {false, true}) {
        Surface s(400, 180);
        Harness h(&s);
        h.ui.set_theme(dark ? aino::Theme::dark() : aino::Theme::light());
        Driver d{h.ui, 400, 180};
        int selected = 0;
        const Rect box(20, 30, 200, 30);
        auto draw = [&] {
            h.ui.clear(h.ui.theme().window_bg);
            h.ui.segmented({"Light", "Dark"}, &selected, box);
        };
        d.idle(draw);
        const auto before = s.at(70, 32);
        d.key(aino::KEY_TAB, draw);
        const auto first_focus = h.ui.focused_id();
        d.idle(draw);
        const auto focused = s.at(70, 32);
        check(std::abs(int(focused.r) - int(before.r)) > 30,
              "selected segment has a contrasting keyboard focus indicator");
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto other = s.at(170, 31);
        check(int(other.b) - int(other.r) > 15 && selected == 0,
              "Tab indicates the unselected segment without changing selection");
        d.key(aino::KEY_SPACE, draw);
        check(selected == 1, "Space selects the focused segment");
        d.key(aino::KEY_TAB, draw, true);
        check(h.ui.focused_id() == first_focus && selected == 1,
              "Shift+Tab moves focus back without changing selection");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        int selected = 0;
        auto draw = [&] { h.ui.segmented({"A", "B"}, &selected, {20, 30, 200, 30}, aino::Style().off()); };
        d.key(aino::KEY_TAB, draw);
        check(!h.ui.focused_id(), "disabled segmented control is skipped by Tab");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        int clicked = -1;
        auto draw = [&] { h.ui.clear(aino::Color::white()); h.ui.button_group({"A", "B"}, &clicked, {20, 30, 200, 30}); };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(120, 45);
        check(int(p.b) - int(p.r) > 15, "group separator cannot overwrite a focused item's indicator");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        int selected = 0;
        const Rect box(20, 30, 220, 32);
        auto draw = [&] { h.ui.clear(aino::Color::white()); h.ui.tabs({"A", "B"}, &selected, box); };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(35, 31);
        check(int(p.b) - int(p.r) > 15, "keyboard-focused tab paints a visible indicator");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        int selected = 0;
        const Rect box(20, 30, 150, 32);
        aino::TabOptions options;
        options.max_width = 70;
        auto draw = [&] { h.ui.tabs({"First", "Second", "Third"}, &selected, box, options, aino::Style()); };
        d.key(aino::KEY_TAB, draw);
        d.key(aino::KEY_TAB, draw);
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto base = h.ui.impl->widget_id("tabs", box);
        check(h.ui.impl->flags[base * 47u + 3u] > 0.0f,
              "partially visible tab scrolls into view when reached by Tab");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        std::string text = "query";
        const Rect box(20, 40, 200, 30);
        auto draw = [&] { h.ui.clear(aino::Color::white()); h.ui.search_field(&text, box); };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(205, 46);
        check(int(p.b) - int(p.r) > 15, "search clear button shows its keyboard focus");
        d.key(aino::KEY_ENTER, draw);
        const auto input_id = h.ui.impl->widget_id("input", box, 0, uint64_t(reinterpret_cast<uintptr_t>(&text)));
        check(text.empty() && h.ui.focused_id() == reinterpret_cast<void*>(uintptr_t(input_id)),
              "keyboard clear returns focus to the search input");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        int stars = 0;
        auto draw = [&] { h.ui.clear(aino::Color::white()); h.ui.rating(&stars, 5, {20, 30, 130, 24}); };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(31, 29);
        check(int(p.b) - int(p.r) > 15, "focused rating star paints an indicator");
        d.key(aino::KEY_SPACE, draw);
        check(stars == 1, "Space activates the focused rating star");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        int page = 0;
        const Rect box(20, 30, 200, 30);
        auto draw = [&] { h.ui.pagination(&page, 3, box); };
        d.key(aino::KEY_TAB, draw);
        const auto base = h.ui.impl->widget_id("pagination", box);
        const Rect first_page(75, 30, 30, 30);
        const auto id = h.ui.impl->widget_id("pg", first_page, base + 1u);
        check(h.ui.focused_id() == reinterpret_cast<void*>(uintptr_t(id)),
              "Tab skips the unavailable previous-page button");
    }
    {
        Surface s(400, 340);
        Harness h(&s);
        Driver d{h.ui, 400, 340};
        int year = 2026, month = 6, day = 15;
        auto draw = [&] { h.ui.clear(aino::Color::white()); h.ui.calendar(&year, &month, &day, {20, 20, 280, 260}); };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(36, 25);
        check(int(p.b) - int(p.r) > 15, "calendar month arrow shows keyboard focus");
        d.key(aino::KEY_ENTER, draw);
        check(month == 5, "Enter activates the focused calendar month arrow");
    }
    {
        Surface s(400, 180);
        Harness h(&s);
        Driver d{h.ui, 400, 180};
        std::string code;
        auto draw = [&] { h.ui.clear(aino::Color::white()); h.ui.input_otp(&code, 6, {20, 30, 220, 40}); };
        d.key(aino::KEY_TAB, draw);
        d.type("123456", draw);
        d.idle(draw);
        const auto p = s.at(205, 36);
        check(code == "123456" && int(p.b) - int(p.r) > 15,
              "completed OTP retains a visible focus indicator on the final cell");
    }
    {
        Surface s(400, 220);
        Harness h(&s);
        Driver d{h.ui, 400, 220};
        const Rect viewport(20, 20, 180, 90);
        float offset = 0;
        auto draw = [&] {
            h.ui.clear(aino::Color::white());
            auto scroll = h.ui.scroll(viewport, 300);
            offset = scroll.offset;
        };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(194, 21);
        check(int(p.b) - int(p.r) > 15, "focused scrollbar remains visible with a focus indicator");
        d.key(aino::KEY_DOWN, draw);
        d.idle(draw);
        check(std::fabs(offset - 44.0f) < 0.01f, "Down scrolls the focused viewport");
        d.key(aino::KEY_PAGEDOWN, draw);
        d.idle(draw);
        check(offset > 44.0f, "Page Down advances the focused viewport");
        d.key(aino::KEY_END, draw);
        d.idle(draw);
        check(std::fabs(offset - 210.0f) < 0.01f, "End reaches the bottom of the focused viewport");
        d.key(aino::KEY_HOME, draw);
        d.idle(draw);
        check(offset == 0.0f, "Home returns the focused viewport to the top");
    }
    {
        Surface s(400, 220);
        Harness h(&s);
        Driver d{h.ui, 400, 220};
        auto draw = [&] { auto scroll = h.ui.scroll({20, 20, 180, 90}, 90); };
        d.key(aino::KEY_TAB, draw);
        check(!h.ui.focused_id(), "a non-scrolling viewport adds no Tab stop");
    }
    {
        Surface s(400, 220);
        Harness h(&s);
        Driver d{h.ui, 400, 220};
        aino::GlassPanel glass(20);
        const Rect bounds(60, 40, 120, 70);
        Rect panel;
        auto draw = [&] { h.ui.clear(aino::Color::white()); panel = glass.draw(h.ui, bounds); };
        d.key(aino::KEY_TAB, draw);
        d.idle(draw);
        const auto p = s.at(120, 39);
        check(int(p.b) - int(p.r) > 15, "draggable glass panel shows keyboard focus");
        d.key(aino::KEY_RIGHT, draw);
        check(std::fabs(panel.x - 64.0f) < 0.01f, "arrow key moves the focused glass panel");
        d.key(aino::KEY_RIGHT, draw, true);
        check(std::fabs(panel.x - 80.0f) < 0.01f, "Shift accelerates glass-panel keyboard movement");
        d.drag(panel.x + 5, panel.y + 5, panel.x + 25, panel.y + 5, draw);
        check(std::fabs(panel.x - 100.0f) < 0.01f, "mouse dragging remains available after keyboard movement");
    }
    {
        Surface s(400, 220);
        Harness h(&s);
        Driver d{h.ui, 400, 220};
        aino::GlassPanel glass(0);
        auto draw = [&] { glass.draw(h.ui, {60, 40, 120, 70}); };
        d.key(aino::KEY_TAB, draw);
        check(!h.ui.focused_id(), "glass panel without a drag region is skipped by Tab");
    }
}

static void test_sidebar_and_overlay_keyboard() {
    std::printf("[19] Sidebar and Overlay Keyboard\n");
    {
        Surface s(360, 180);
        Harness h(&s);
        Driver d{h.ui, 360, 180};
        bool activated = false;
        const Rect nav(16.0f, 20.0f, 140.0f, 32.0f);
        const Rect other(16.0f, 60.0f, 140.0f, 32.0f);
        int page = 0;
        const uint64_t nav_id = aino::detail::make_id("navitem", nav,
            aino::detail::hash_string("Connections"));
        auto draw = [&]() {
            activated = h.ui.nav_item("Connections", page == 0, nav);
            if (activated) page = 0;
            if (h.ui.nav_item("Settings", page == 1, other)) page = 1;
        };
        d.idle(draw);
        d.key(aino::KEY_TAB, draw);
        check(h.ui.focused_id() == reinterpret_cast<void*>(uintptr_t(nav_id)), "Tab focuses sidebar navigation item");
        d.key(aino::KEY_ENTER, draw);
        check(activated, "Enter activates focused sidebar navigation item");
        d.key(aino::KEY_DOWN, draw);
        d.idle(draw);
        check(page == 1, "Arrow Down focuses and selects the next sidebar page");
        d.key(aino::KEY_HOME, draw);
        d.idle(draw);
        check(page == 0, "Home returns to the first sidebar page");
    }
    {
        Surface s(400, 240);
        Harness h(&s);
        Driver d{h.ui, 400, 240};
        int selected = -1;
        const Rect trigger(20.0f, 20.0f, 160.0f, 32.0f);
        const std::vector<std::string> items = {"First", "Second", "Third"};
        auto draw = [&]() { h.ui.menu("Actions", items, &selected, trigger); };
        d.idle(draw);
        d.key(aino::KEY_TAB, draw);
        d.key(aino::KEY_ENTER, draw);
        check(selected == -1, "Opening Enter does not also activate the first menu action");
        const uint64_t second_id = aino::detail::popup_item_id(aino::detail::make_id("menu", trigger), 1);
        d.key(aino::KEY_DOWN, draw);
        check(h.ui.focused_id() == reinterpret_cast<void*>(uintptr_t(second_id)),
              "Arrow Down moves menu focus to the next item");
        d.key(aino::KEY_ENTER, draw);
        check(selected == 1, "Enter activates the focused overlay menu item", "selected=" + std::to_string(selected));
    }
    {
        Surface s(420, 260);
        Harness h(&s);
        Driver d{h.ui, 420, 260};
        bool open = true, activated = false;
        const Rect panel(180.0f, 0.0f, 240.0f, 260.0f);
        auto draw = [&]() {
            h.ui.drawer("Details", &open, panel, [&](const Rect& content) {
                activated = h.ui.button("Apply", Rect(content.x, content.y, 120.0f, 32.0f));
            });
        };
        const Rect content(panel.x + 20.0f, 64.0f, 120.0f, 32.0f);
        const uint64_t apply_id = aino::detail::make_id("button", content,
            aino::detail::hash_string("Apply"));
        d.idle(draw);
        d.key(aino::KEY_TAB, draw);
        check(h.ui.focused_id() == reinterpret_cast<void*>(uintptr_t(apply_id)),
              "Tab reaches an action inside an open drawer");
        d.move(content.cx(), content.cy(), draw);
        d.idle(draw);
        check(!h.ui.impl->hover_would_change(content.cx() + 1, content.cy()),
              "drawer pointer motion inside the same control does not force redraws");
        check(h.ui.impl->hover_would_change(content.right() + 5, content.cy()),
              "drawer pointer motion across a control boundary still requests a frame");
        d.key(aino::KEY_ENTER, draw);
        check(activated, "Enter activates a drawer action");
        d.key(aino::KEY_ESC, draw);
        check(!open, "Escape closes the focused drawer overlay");
    }
    {
        Surface s(500, 360);
        Harness h(&s);
        Driver d{h.ui, 500, 360};
        bool open = false;
        int actions = 0, background_actions = 0;
        const Rect trigger(20, 20, 140, 32);
        const auto trigger_id = aino::detail::make_id("popover", trigger);
        auto draw = [&]() {
            h.ui.popover("Details", &open, trigger, {180, 70}, [&](const Rect& content) {
                if (h.ui.button("Apply", Rect(content.x, content.y, 100, 30))) ++actions;
            });
            if (h.ui.button("Background", {300, 260, 140, 32})) ++background_actions;
        };
        d.idle(draw);
        d.key(aino::KEY_TAB, draw);
        d.key(aino::KEY_ENTER, draw);
        check(open && actions == 0, "Opening popover moves focus without activating its action");
        d.key(aino::KEY_ENTER, draw);
        check(actions == 1 && background_actions == 0,
              "Popover action accepts Enter while pointer stays outside its panel");
        d.key(aino::KEY_ESC, draw);
        check(!open && h.ui.focused_id() == reinterpret_cast<void*>(uintptr_t(trigger_id)),
              "Closing popover restores focus to its trigger");
    }
}

static void test_textarea_tab_navigation() {
    std::printf("[20] Textarea Tab Navigation\n");
    Surface s(420, 300);
    Harness h(&s);
    Driver d{h.ui, 420, 300};
    auto& ui = h.ui;
    std::string value = "first\nsecond";
    const std::string original = value;
    const Rect before(20, 10, 120, 30), editor(20, 50, 360, 160), after(20, 230, 120, 30);
    const uint64_t editor_id = ui.impl->widget_id("textarea", editor, 0,
        uint64_t(reinterpret_cast<uintptr_t>(&value)));
    const uint64_t after_id = ui.impl->widget_id("button", after, aino::detail::hash_string("After"));
    bool changed = false;
    auto draw = [&]() {
        ui.button("Before", before);
        changed = ui.textarea(&value, editor);
        ui.button("After", after);
    };
    auto tab = [&](bool reverse) {
        ui.begin_frame(420, 300, 1.0f / 60.0f, 1);
        ui.impl->input.key_pressed[aino::KEY_TAB] = true;
        ui.impl->input.key_shift[aino::KEY_TAB] = reverse;
        ui.impl->input.text_input = "\t";
        draw();
        ui.end_frame();
    };
    auto focus_is = [&](uint64_t id) { return ui.focused_id() == reinterpret_cast<void*>(uintptr_t(id)); };
    d.idle(draw);
    d.key(aino::KEY_TAB, draw);
    tab(false);
    check(focus_is(editor_id) && value == original && !changed,
          "Tab enters textarea without inserting its text event");
    d.type("\t", draw);
    check(value == original && !changed, "Delayed Tab character does not indent textarea");
    tab(false);
    check(focus_is(after_id) && value == original && !changed,
          "One Tab leaves textarea without changing text");
    tab(true);
    check(focus_is(editor_id) && value == original, "Shift+Tab returns to textarea without indenting");
    ui.impl->sel_anchor = 0;
    ui.impl->caret = 5;
    d.type("\t", draw);
    check(value == original && !changed && ui.impl->sel_anchor == 0 && ui.impl->caret == 5,
          "Tab character preserves selection and caret");
    check(!ui.impl->edit_stack.get_if(editor_id), "Tab navigation creates no undo entry");
    ui.impl->get_clipboard_async = [](std::function<void(std::string)> complete) { complete("\tindent"); };
    ui.begin_frame(420, 300, 1.0f / 60.0f, 1);
    ui.impl->input.key_pressed['V'] = true;
    ui.impl->input.key_ctrl['V'] = true;
    draw();
    ui.end_frame();
    d.idle(draw);
    check(value == "\tindent\nsecond", "Clipboard paste preserves Tab indentation");
}

static void test_grapheme_boundaries() {
    std::printf("[18] Unicode Grapheme Boundaries\n");
    const std::string text = "e\xCC\x81" "👨‍👩‍👧‍👦" "🇨🇳";
    const aino::detail::GraphemeMap map(text);
    check(map.count() == 3, "combining mark, ZWJ family, and flag each form one editing unit");
    check(map.byte_offset(1) == 3 && map.byte_offset(2) == 28 && map.byte_offset(3) == text.size(),
          "grapheme boundaries map to UTF-8 byte offsets");
    check(aino::utf8_previous_grapheme(text, aino::utf8_count(text)) == 9,
          "previous boundary skips the entire regional-indicator pair");
    check(aino::utf8_next_grapheme(text, 0) == 2,
          "next boundary skips base letter and combining mark");
    for (const std::string& lines : {std::string(), std::string("a\r\nb\n\n") + text,
                                     text + "\n\xcc\x81"
                                            "x",
                                     std::string("\n\r\n")}) {
        const aino::detail::GraphemeMap reference(lines);
        for (int cp = -2; cp <= aino::utf8_count(lines) + 2; ++cp) {
            check(aino::utf8_snap_grapheme(lines, cp) == reference.snap_codepoint(cp) &&
                      aino::utf8_snap_grapheme(lines, cp, true) == reference.snap_codepoint(cp, true) &&
                      aino::utf8_previous_grapheme(lines, cp) == reference.previous_codepoint(cp) &&
                      aino::utf8_next_grapheme(lines, cp) == reference.next_codepoint(cp),
                  "line-local grapheme mapping preserves full-map boundaries including CRLF and clamping");
        }
    }
}

// ---------------------------------------------------------------- 1. Toggle
static void test_toggle() {
    std::printf("[1] Toggle\n");
    Surface s(360, 200);
    Harness h(&s);
    Driver d{h.ui, 360, 200};
    aino::Ui& ui = h.ui;

    bool v = false;
    const Rect box(20.0f, 20.0f, 100.0f, 32.0f);
    auto draw = [&]() { ui.toggle_button("粗体", &v, box); };

    d.click(box.cx(), box.cy(), draw);
    check(v, "点击后变成 true");

    // 选中态必须有底色：否则"按下去"这个动作在视觉上是无痕的
    d.idle(draw);
    const aino::Color mid = s.at(box.x + 6.0f, box.cy());
    check(mid.r < 250 || mid.g < 250 || mid.b < 250, "选中态有底色（不是纯白）",
          std::to_string(mid.r) + "," + std::to_string(mid.g) + "," + std::to_string(mid.b));

    d.click(box.cx(), box.cy(), draw);
    check(!v, "再点变回 false");

    // 点框外不该翻状态
    d.click(box.right() + 40.0f, box.cy(), draw);
    check(!v, "点框外不改变状态");
}

// ---------------------------------------------------------------- 2. Toggle Group
static void test_toggle_group() {
    std::printf("[2] Toggle Group\n");
    Surface s(360, 200);
    Harness h(&s);
    Driver d{h.ui, 360, 200};
    aino::Ui& ui = h.ui;

    int idx = 0;
    const Rect box(20.0f, 20.0f, 240.0f, 34.0f);
    const std::vector<std::string> items = {"日", "周", "月"};
    auto draw = [&]() { ui.toggle_group(items, &idx, box); };

    d.click(box.x + 40.0f, box.cy(), draw);
    check(idx == -1, "点已选中项 → 取消（-1）", "idx=" + std::to_string(idx));

    d.click(box.x + 120.0f, box.cy(), draw);
    check(idx == 1, "点第二项 → 1", "idx=" + std::to_string(idx));

    d.click(box.x + 200.0f, box.cy(), draw);
    check(idx == 2, "点第三项 → 2", "idx=" + std::to_string(idx));
}

// ---------------------------------------------------------------- 3. Button Group
static void test_button_group() {
    std::printf("[3] Button Group\n");
    Surface s(360, 200);
    Harness h(&s);
    Driver d{h.ui, 360, 200};
    aino::Ui& ui = h.ui;

    int hit = -1;
    const Rect box(20.0f, 20.0f, 240.0f, 34.0f);
    const std::vector<std::string> items = {"复制", "粘贴", "剪切"};
    auto draw = [&]() { ui.button_group(items, &hit, box); };

    d.click(box.x + 120.0f, box.cy(), draw);
    check(hit == 1, "点第二格 → 1", "hit=" + std::to_string(hit));

    d.click(box.x + 40.0f, box.cy(), draw);
    check(hit == 0, "点第一格 → 0", "hit=" + std::to_string(hit));
}

// ---------------------------------------------------------------- 4. Input Group
static void test_input_group() {
    std::printf("[4] Input Group\n");
    Surface s(360, 200);
    Harness h(&s);
    Driver d{h.ui, 360, 200};
    aino::Ui& ui = h.ui;

    std::string v;
    const Rect box(20.0f, 20.0f, 240.0f, 36.0f);
    auto draw = [&]() { ui.input_group(&v, "¥", "元", box); };

    // 外框四条边必须**完整**。曾经 input() 会把"显式传的透明底"当成"没传"，
    // 在 inner（整高）上铺一层 th.window_bg —— 上下两条边的中间段被这层白底吃掉，
    // 只剩前后缀那两小段。用户看到的是"两个上下排列的输入框中间那条横线没了"。
    //
    // 判据是"边框处比框内白底更暗"，不能只判"够暗"：Surface 里 box 以上的
    // canvas 是未初始化的 (0,0,0,0)，扫到那里会把断言骗成通过。
    d.idle(draw);
    {
        auto darkest = [&](float y0, float y1) {
            float d = 1.0f;
            for (float y = y0; y <= y1; y += 0.5f)
                d = std::min(d, s.at(box.cx(), y).luminance());
            return d;
        };
        const float inner_luma = s.at(box.cx(), box.y + 4.0f).luminance();
        const float top = darkest(box.y + 0.5f, box.y + 1.5f);
        const float bot = darkest(box.bottom() - 1.5f, box.bottom() - 0.5f);
        check(top + 0.02f < inner_luma, "外框上边在中线处完整",
              "edge=" + std::to_string(top) + " inner=" + std::to_string(inner_luma));
        check(bot + 0.02f < inner_luma, "外框下边在中线处完整",
              "edge=" + std::to_string(bot) + " inner=" + std::to_string(inner_luma));
    }

    d.click(box.cx(), box.cy(), draw);      // 聚焦
    d.type("128", draw);
    check(v == "128", "能输入（前缀后缀不挡字符）", "v=" + v);

    // 前后缀区域不该把点击"吃掉"后什么都不发生 —— 这里断言的是
    // 前后缀区域与输入区均可聚焦。
    d.click(box.right() - 8.0f, box.cy(), draw);
    d.type("9", draw);
    check(v == "1289", "点后缀附近仍然在输入框里", "v=" + v);
}

// ---------------------------------------------------------------- 5. Input OTP
static void test_otp() {
    std::printf("[5] Input OTP\n");
    Surface s(360, 200);
    Harness h(&s);
    Driver d{h.ui, 360, 200};
    aino::Ui& ui = h.ui;

    std::string v;
    const Rect box(20.0f, 20.0f, 300.0f, 44.0f);
    auto draw = [&]() { ui.input_otp(&v, 6, box); };

    d.click(box.cx(), box.cy(), draw);      // 聚焦
    d.type("12a3", draw);
    check(v == "123", "只收数字", "v=" + v);

    d.key(aino::KEY_BACKSPACE, draw);
    check(v == "12", "退格删一位", "v=" + v);

    d.type("4567890", draw);
    check(v.size() == 6, "超过格数被截断", "size=" + std::to_string(v.size()));
    check(v == "124567", "内容按顺序填入、多的丢掉", "v=" + v);
    v.clear();
    d.idle(draw);
    ui.impl->get_clipboard_async = [](std::function<void(std::string)> callback) { callback("12a345678"); };
    ui.begin_frame(360, 200, .016f, 1);
    ui.impl->input.key_pressed['V'] = true;
    ui.impl->input.key_ctrl['V'] = true;
    draw(); ui.end_frame();
    d.idle(draw);
    check(v == "123456", "OTP clipboard paste filters digits and respects its length");
}

// ---------------------------------------------------------------- 6. Field
static void test_field() {
    std::printf("[6] Field\n");
    Surface s(360, 240);
    Harness h(&s);
    Driver d{h.ui, 360, 240};
    aino::Ui& ui = h.ui;

    const float ctrl_h = 36.0f;
    const float want = ui.field_height("邮箱", "不会公开", "", ctrl_h);
    float got_h = -1.0f;
    const Rect box(20.0f, 20.0f, 240.0f, want);

    auto draw = [&]() {
        ui.field("邮箱", "不会公开", "", box, [&](const Rect& r) {
            got_h = r.h;
            ui.panel(r, aino::Style().background(aino::Color(240, 240, 240)));
        });
    };
    d.idle(draw);

    check(want > ctrl_h, "field_height 把标签和说明算进去了",
          "want=" + std::to_string(want) + " ctrl=" + std::to_string(ctrl_h));
    check(got_h > 0.0f && std::fabs(got_h - ctrl_h) < 1.5f,
          "控件槽高度 == 传入的 control_h",
          "got=" + std::to_string(got_h) + " want=" + std::to_string(ctrl_h));
}

// ---------------------------------------------------------------- 7. Item
static void test_item() {
    std::printf("[7] Item\n");
    Surface s(360, 200);
    Harness h(&s);
    Driver d{h.ui, 360, 200};
    aino::Ui& ui = h.ui;

    int hits = 0;
    const Rect box(20.0f, 20.0f, 260.0f, 52.0f);
    auto draw = [&]() { if (ui.item("张伟", "a@b.com", "管理员", box)) ++hits; };

    d.click(box.cx(), box.cy(), draw);
    check(hits == 1, "整行可点（不只是文字区）", "hits=" + std::to_string(hits));

    d.click(box.x + 2.0f, box.y + 2.0f, draw);
    check(hits == 2, "左上角也在命中区内", "hits=" + std::to_string(hits));
}

// ---------------------------------------------------------------- 8. Pagination
static void test_pagination() {
    std::printf("[8] Pagination\n");
    Surface s(420, 200);
    Harness h(&s);
    Driver d{h.ui, 420, 200};
    aino::Ui& ui = h.ui;

    int page = 2;
    const Rect box(10.0f, 20.0f, 320.0f, 32.0f);
    auto draw = [&]() { ui.pagination(&page, 20, box); };

    d.idle(draw);
    // total=20、page=2 时槽位固定 7 个：< 1 … 3 … 20 >
    // 整组在 box 里居中，起点要加上 (box.w - 7*sw)/2
    const float sw = 32.0f;
    const float x0 = box.x + (box.w - sw * 7.0f) * 0.5f;
    auto slot = [&](int i) { return x0 + sw * (float(i) + 0.5f); };

    d.click(slot(0), box.cy(), draw);                        // 上一页
    check(page == 1, "上一页 → 1", "page=" + std::to_string(page));

    d.click(slot(1), box.cy(), draw);                        // 页码 1
    check(page == 0, "点第 1 页 → 0（内部 0 基）", "page=" + std::to_string(page));

    d.click(slot(0), box.cy(), draw);                        // 已到第一页
    check(page == 0, "第一页再按上一页不越界", "page=" + std::to_string(page));

    d.click(slot(5), box.cy(), draw);                        // 最后一页（20）
    check(page == 19, "点最后一页 → 19", "page=" + std::to_string(page));

    d.click(slot(6), box.cy(), draw);                        // 下一页
    check(page == 19, "末页再按下一页不越界", "page=" + std::to_string(page));
}

// ---------------------------------------------------------------- 9. Calendar
static void test_calendar() {
    std::printf("[9] Calendar\n");
    // 纯日期运算先单独验：闰年/星期算错的话，格子整体会偏一格
    check(aino::detail::days_in_month(2024, 2) == 29, "2024-02 有 29 天");
    check(aino::detail::days_in_month(2026, 2) == 28, "2026-02 有 28 天");
    check(aino::detail::weekday_of(2026, 10, 22) == 4, "2026-10-22 是周四");
    check(aino::detail::weekday_of(2026, 10, 1) == 4, "2026-10-01 是周四");

    Surface s(320, 260);
    Harness h(&s);
    Driver d{h.ui, 320, 260};
    aino::Ui& ui = h.ui;

    int y = 2026, m = 10, day = 15;
    const Rect box(10.0f, 10.0f, 280.0f, 240.0f);
    auto draw = [&]() { ui.calendar(&y, &m, &day, box); };

    d.idle(draw);
    // 头部高 42，星期行 26 → 网格从 78 起；格 40×27
    const float cw = 280.0f / 7.0f, ch = (240.0f - 68.0f) / 6.0f;
    const float gx = box.x + cw * 4.5f;             // 周四
    const float gy = box.y + 68.0f + ch * 0.5f;     // 第 1 行
    d.click(gx, gy, draw);
    check(day == 1, "点第 1 行第 5 列 → 1 号", "day=" + std::to_string(day));

    // 翻到下个月
    const Rect next_r(box.right() - 42.0f * 0.7f - 2.0f, box.y + 6.0f, 42.0f * 0.7f, 42.0f * 0.7f);
    d.click(next_r.cx(), next_r.cy(), draw);
    check(m == 11, "点右箭头 → 11 月", "m=" + std::to_string(m));

    const Rect prev_r(box.x + 2.0f, box.y + 6.0f, 42.0f * 0.7f, 42.0f * 0.7f);
    d.click(prev_r.cx(), prev_r.cy(), draw);
    check(m == 10, "点左箭头 → 回到 10 月", "m=" + std::to_string(m));

    // 跨年：从 2026-1 往前翻 → 2025-12
    y = 2026; m = 1;
    d.idle(draw);
    d.click(prev_r.cx(), prev_r.cy(), draw);
    check(y == 2025 && m == 12, "1 月往前翻 → 上一年 12 月",
          std::to_string(y) + "-" + std::to_string(m));
    const int old_y = y, old_m = m, old_day = day;
    auto disabled = [&] { ui.calendar(&y, &m, &day, box, aino::Style().off()); };
    d.click(next_r.cx(), next_r.cy(), disabled);
    d.click(gx, gy, disabled);
    check(y == old_y && m == old_m && day == old_day, "disabled calendar ignores navigation and date clicks");
}

// ---------------------------------------------------------------- 10. Popover
static void test_popover() {
    std::printf("[10] Popover\n");
    Surface s(400, 300);
    Harness h(&s);
    Driver d{h.ui, 400, 300};
    aino::Ui& ui = h.ui;

    bool open = false;
    int  content_drawn = 0;
    int  clicks_under = 0;
    const Rect trig(20.0f, 20.0f, 100.0f, 32.0f);
    const Rect under(20.0f, 200.0f, 100.0f, 32.0f);   // 面板外的按钮

    auto draw = [&]() {
        if (ui.button("下层", under)) ++clicks_under;
        ui.popover("排序", &open, trig, aino::Vec2(160.0f, 80.0f), [&](const Rect& c) {
            ++content_drawn;
            ui.label("内容", c);
        });
    };

    d.idle(draw);
    d.click(trig.cx(), trig.cy(), draw);
    check(open, "点触发器 → 打开");

    const int before = content_drawn;
    const int defer_n = d.defers(draw);
    check(content_drawn > before, "内容回调被调用");
    check(defer_n > 0, "面板走 deferred（帧末绘制）", "defers=" + std::to_string(defer_n));

    const int under_before = clicks_under;
    d.click(under.cx(), under.cy(), draw);
    check(!open, "点面板外 → 关闭");
    check(clicks_under == under_before, "关闭的那一下不穿透到下层按钮",
          std::to_string(clicks_under - under_before) + " 次");
}

// ---------------------------------------------------------------- 11. Alert Dialog
static void test_alert_dialog() {
    std::printf("[11] Alert Dialog\n");
    Surface s(500, 360);
    Harness h(&s);
    Driver d{h.ui, 500, 360};
    aino::Ui& ui = h.ui;

    bool open = true;
    bool confirmed = false;
    const Rect box(80.0f, 90.0f, 340.0f, 160.0f);

    auto draw = [&]() {
        confirmed = ui.alert_dialog("删除？", "删了就没了", "删除", "取消", &open, box,
                                    aino::Style().destructive());
    };

    d.idle(draw);
    check(open, "初始是打开态");

    // 按钮几何跟库同源：通宽 28 高的选项行，其上 16 是取消胶囊
    const float pad = 20.0f, btn_h = 28.0f;
    const Rect ok_r(box.x + pad, box.bottom() - 16.0f - btn_h * 2.0f - 16.0f,
                    box.w - pad * 2.0f, btn_h);
    d.click(ok_r.cx(), ok_r.cy(), draw);
    check(confirmed, "点确认 → 返回 true");
    check(!open, "确认后自动关闭");

    // 取消
    open = true;
    auto draw2 = [&]() {
        confirmed = ui.alert_dialog("删除？", "删了就没了", "删除", "取消", &open, box,
                                    aino::Style().destructive());
    };
    d.idle(draw2);
    const float no_w = ui.text_width("取消", 14.0f, 500) + 32.0f;
    const Rect no_r(ok_r.x - 8.0f - no_w, ok_r.y, no_w, btn_h);
    d.click(no_r.cx(), no_r.cy(), draw2);
    check(!confirmed && !open, "点取消 → 不确认，但关闭");

    // 点遮罩
    open = true;
    d.idle(draw2);
    d.click(10.0f, 10.0f, draw2);
    check(!open, "点遮罩 → 关闭");
}

// ---------------------------------------------------------------- 12. Drawer
static void test_drawer() {
    std::printf("[12] Drawer\n");
    Surface s(500, 360);
    Harness h(&s);
    Driver d{h.ui, 500, 360};
    aino::Ui& ui = h.ui;

    bool open = true;
    int  drawn = 0;
    const Rect panel(200.0f, 0.0f, 300.0f, 360.0f);

    auto draw = [&]() {
        ui.drawer("详情", &open, panel, [&](const Rect& c) {
            ++drawn;
            ui.label("内容", c);
        });
    };

    d.idle(draw);
    check(open, "打开态");
    check(drawn > 0, "内容回调被调用");

    d.click(panel.right() - 30, panel.y + 27, draw);
    check(open, "抽屉标题区域没有隐藏关闭热区");

    // 点面板外关闭
    d.click(40.0f, 180.0f, draw);
    check(!open, "点遮罩 → 关闭");

    // 关闭后不再调内容
    const int before = drawn;
    d.idle(draw);
    check(drawn == before, "关闭后不再绘制内容");
}

// ---------------------------------------------------------------- 13. Context Menu
static void test_context_menu() {
    std::printf("[13] Context Menu\n");
    Surface s(400, 300);
    Harness h(&s);
    Driver d{h.ui, 400, 300};
    aino::Ui& ui = h.ui;

    int chosen = -1;
    const Rect area(40.0f, 40.0f, 200.0f, 120.0f);
    const std::vector<std::string> items = {"标记已读", "归档", "删除"};
    auto draw = [&]() { ui.context_menu(area, items, &chosen, aino::Style()); };

    d.idle(draw);
    check(chosen == -1, "初始没有选中");

    // 区域外右键不该弹
    d.right_click(10.0f, 10.0f, draw);
    const int flag_off = int(ui.impl->flags[aino::detail::make_id("ctxmenu", area, uint64_t(items.size()))] + 0.5f);
    check(flag_off == 0, "区域外右键不弹出");

    d.right_click(100.0f, 100.0f, draw);
    const int flag_on = int(ui.impl->flags[aino::detail::make_id("ctxmenu", area, uint64_t(items.size()))] + 0.5f);
    check(flag_on == 1, "区域内右键 → 弹出");

    // 列表从点击处开始，行高跟着 kit 的 Menu/Height Medium = 24（旧的 32 是
    // Web 菜单的比例），内边距 8 上下各半 = 4。
    const float ih = 24.0f;
    d.click(100.0f + 60.0f, 100.0f + 4.0f + ih * 1.5f, draw);
    check(chosen == 1, "点第二项 → 1", "chosen=" + std::to_string(chosen));
}

// ---------------------------------------------------------------- 14. Combobox
static void test_combobox() {
    std::printf("[14] Combobox\n");
    Surface s(400, 320);
    Harness h(&s);
    Driver d{h.ui, 400, 320};
    aino::Ui& ui = h.ui;

    int idx = -1;
    const Rect box(20.0f, 20.0f, 200.0f, 36.0f);
    const std::vector<std::string> items = {"C++", "Rust", "Go", "Zig"};
    auto draw = [&]() { ui.combobox(items, &idx, box); };

    d.idle(draw);
    d.click(box.cx(), box.cy(), draw);
    const int opened = int(ui.impl->flags[aino::detail::make_id("combobox", box)] + 0.5f);
    check(opened == 1, "点触发器 → 展开");

    const uint64_t search_id = ui.impl->widget_id("combobox_search", box,
        aino::detail::make_id("combobox", box));
    d.click(70.0f, 75.0f, draw);
    check(ui.focused_id() == reinterpret_cast<void*>(uintptr_t(search_id)),
          "点击搜索框 → 搜索框获得独立焦点");

    // 打字过滤到只剩 Rust / (Go 含 'u'? 不) —— "Ru" 只匹配 Rust
    d.type("Ru", draw);
    const std::string q = ui.impl->strings[aino::detail::make_id("combobox", box)];
    check(q == "Ru", "搜索词记下来了", "q=" + q);
    check(ui.impl->hover_would_change(71.0f, 75.0f),
          "pointer movement can take over keyboard-filtered combobox navigation");
    d.move(71.0f, 75.0f, draw);
    check(ui.impl->focus_by_mouse && !ui.impl->hover_would_change(72.0f, 75.0f),
          "combobox does not redraw repeatedly once pointer navigation takes over");

    d.key(aino::KEY_ENTER, draw);
    check(idx == 1, "回车选中过滤后的第一项（Rust）", "idx=" + std::to_string(idx));
    const int closed = int(ui.impl->flags[aino::detail::make_id("combobox", box)] + 0.5f);
    check(closed == 0, "选中后自动收起");
    const std::string q2 = ui.impl->strings[aino::detail::make_id("combobox", box)];
    check(q2.empty(), "收起后搜索词被清空", "q=" + q2);
}

// ---------------------------------------------------------------- 15. Split Pane
static void test_split_pane() {
    std::printf("[15] Split Pane\n");
    Surface s(400, 240);
    Harness h(&s);
    Driver d{h.ui, 400, 240};
    aino::Ui& ui = h.ui;

    float ratio = 0.5f;
    Rect a, b;
    const Rect box(20.0f, 20.0f, 320.0f, 160.0f);
    auto draw = [&]() { ui.split_pane(&ratio, box, &a, &b, true, 0.2f); };

    d.idle(draw);
    check(std::fabs(a.w + b.w + 7.0f - box.w) < 1.0f, "左右两块 + 分隔条 == 总宽",
          std::to_string(a.w) + "+" + std::to_string(b.w));

    d.drag(box.x + box.w * 0.5f, box.cy(), box.x + box.w * 0.75f, box.cy(), draw);
    check(std::fabs(ratio - 0.75f) < 0.02f, "拖动后 ratio ≈ 0.75",
          "ratio=" + std::to_string(ratio));

    // 拖到最左也不许越界（min_ratio=0.2）
    d.drag(box.x + box.w * ratio, box.cy(), box.x - 100.0f, box.cy(), draw);
    check(ratio >= 0.199f, "拖出左边界被夹在 min_ratio",
          "ratio=" + std::to_string(ratio));
}

// ---------------------------------------------------------------- 15.6 Menubar
static void test_menubar() {
    std::printf("[15.6] Menubar\n");
    Surface s(400, 260);
    Harness h(&s);
    Driver d{h.ui, 400, 260};
    aino::Ui& ui = h.ui;

    const Rect bar(0.0f, 0.0f, 400.0f, 34.0f);
    const std::vector<std::string> labels = {"文件", "编辑", "视图"};
    const std::vector<std::vector<std::string>> items = {
        {"新建", "打开", "保存"},
        {"撤销", "重做", "粘贴"},
        {"放大", "缩小"},
    };
    aino::MenuPick got;
    auto draw = [&]() { got = ui.menubar(labels, items, bar); };

    const uint64_t id = aino::detail::make_id("menubar", bar);
    auto open_of = [&]() { return int(ui.impl->flags[id] + 0.5f) - 1; };

    // 顶级项宽度 = 文字宽 + 左右各 12（与实现一致，纯为了算出点击点）
    const float fs = ui.theme().font_size;
    std::vector<float> tx(labels.size());
    {
        float x = bar.x + 4.0f;
        for (size_t i = 0; i < labels.size(); ++i) {
            tx[i] = x;
            x += ui.text_width(labels[i], fs, 500) + 24.0f;
        }
    }

    d.idle(draw);
    check(open_of() == -1, "初始全关", "open=" + std::to_string(open_of()));

    d.key(aino::KEY_TAB, draw);
    d.key(aino::KEY_RIGHT, draw);
    d.key(aino::KEY_ENTER, draw);
    d.key(aino::KEY_DOWN, draw);
    d.key(aino::KEY_ENTER, draw);
    check(got.menu == 1 && got.item == 1, "菜单栏支持方向键导航并回车选择",
          "menu=" + std::to_string(got.menu) + " item=" + std::to_string(got.item));
    check(open_of() == -1, "键盘选择后菜单栏收起");

    d.click(tx[0] + 20.0f, bar.cy(), draw);
    check(open_of() == 0, "点「文件」→ 展开第 0 个", "open=" + std::to_string(open_of()));

    // 这条是 menubar 与 menu 的唯一区别，也是它值得单独存在的原因
    d.move(tx[2] + 20.0f, bar.cy(), draw);
    check(open_of() == 2, "鼠标划到「视图」→ 自动切过去", "open=" + std::to_string(open_of()));

    // 上一帧已把整条菜单栏 + 列表 claim 进去，所以这一帧点得动
    const float item_h = std::max(bar.h, 32.0f);
    const float ly0 = bar.bottom() + 3.0f + 4.0f;      // list.y + 4
    d.click(tx[2] + 70.0f, ly0 + item_h * 1.0f + item_h * 0.5f, draw);
    check(got.menu == 2 && got.item == 1, "点「视图 → 缩小」拿到 menu=2 item=1",
          "menu=" + std::to_string(got.menu) + " item=" + std::to_string(got.item));
    check(open_of() == -1, "选中后自动收起", "open=" + std::to_string(open_of()));

    d.click(tx[0] + 20.0f, bar.cy(), draw);
    check(open_of() == 0, "可以再打开", "open=" + std::to_string(open_of()));
    d.click(200.0f, 220.0f, draw);
    check(open_of() == -1, "点菜单栏外面 → 收起", "open=" + std::to_string(open_of()));

    // 收起之后下一帧不该再挡住页面控件（否则整个窗口就点不动了）
    check(!ui.impl->gate_next, "收起后闸门不再登记", "");
}

// ---------------------------------------------------------------- 15.7 Aspect Ratio
static void test_aspect_rect() {
    std::printf("[15.7] Aspect Ratio\n");
    const Rect r16 = aino::Ui::aspect_rect(Rect(0.0f, 0.0f, 160.0f, 0.0f), 16.0f / 9.0f);
    check(std::fabs(r16.h - 90.0f) < 0.6f, "160 宽 16:9 → 高 90", "h=" + std::to_string(r16.h));
    const Rect r1 = aino::Ui::aspect_rect(Rect(0.0f, 0.0f, 100.0f, 0.0f), 1.0f);
    check(std::fabs(r1.h - 100.0f) < 0.6f, "1:1 → 高 == 宽", "h=" + std::to_string(r1.h));
    const Rect rz = aino::Ui::aspect_rect(Rect(0.0f, 0.0f, 100.0f, 50.0f), 0.0f);
    check(rz.h == 50.0f, "ratio <= 0 时原样返回（不出 inf）", "h=" + std::to_string(rz.h));
}

// ---------------------------------------------------------------- 15.5 Hover Card
static void test_hover_card() {
    std::printf("[15.5] Hover Card\n");
    Surface s(400, 300);
    Harness h(&s);
    Driver d{h.ui, 400, 300};
    aino::Ui& ui = h.ui;

    int drawn = 0;
    const Rect anchor(40.0f, 40.0f, 160.0f, 52.0f);
    auto draw = [&]() {
        ui.button("锚点", anchor);
        ui.hover_card(anchor, aino::Vec2(120.0f, 60.0f), [&](const Rect& c) {
            ++drawn;
            ui.label("卡片", c);
        });
    };

    d.idle(draw);
    check(drawn == 0, "鼠标不在锚点上 → 不画");

    d.move(anchor.cx(), anchor.cy(), draw);
    check(drawn > 0, "悬停 → 调用内容回调", "drawn=" + std::to_string(drawn));

    const int n = d.defers(draw);      // 这一帧鼠标还在锚点上
    check(n > 0, "卡片走 deferred", "defers=" + std::to_string(n));

    // 移开就消失
    const int before = drawn;
    d.move(350.0f, 260.0f, draw);
    d.idle(draw);
    check(drawn == before, "鼠标移开 → 不再画");
    auto clipped = [&] {
        ui.push_clip({0, 0, 20, 20});
        ui.hover_card(anchor, {120, 60}, [&](const Rect&) { ++drawn; });
        ui.pop_clip();
    };
    d.move(anchor.cx(), anchor.cy(), clipped);
    check(drawn == before, "clipped anchor cannot open a hover card");
    auto disabled = [&] { ui.hover_card(anchor, {120, 60}, [&](const Rect&) { ++drawn; }, aino::Style().off()); };
    d.idle(disabled);
    check(drawn == before, "disabled hover card cannot call its content renderer");
}

// ---------------------------------------------------------------- 16. 不越界
// 新控件最怕的 bug 是"画到 box 外面"：肉眼在空背景上看不出来，
// 一旦放进卡片/侧栏就会糊到邻居身上。这里对三个控件各验一次。
static void test_no_overflow() {
    std::printf("[16] 绘制不越界\n");
    Surface s(420, 260);
    Harness h(&s);
    Driver d{h.ui, 420, 260};
    aino::Ui& ui = h.ui;

    const Rect box(60.0f, 60.0f, 280.0f, 120.0f);
    const aino::Color white(255, 255, 255, 255);
    auto blank = [&](const std::function<void()>& draw) {
        ui.clear(white);
        draw();
    };

    auto outside_clean = [&](const char* what) {
        // 只看 box 右侧 3px 外的一条竖线，左/上/下同理省略（对称）
        bool clean = true;
        for (float y = box.y; y < box.bottom(); y += 4.0f) {
            const aino::Color c = s.at(box.right() + 2.0f, y);
            if (c.r != 255 || c.g != 255 || c.b != 255) { clean = false; break; }
        }
        check(clean, what, "box 右侧 2px 处被画到了");
    };

    int idx = 0;
    const std::vector<std::string> items = {"日", "周", "月"};

    d.idle([&]() { blank([&]() { ui.toggle_group(items, &idx, box); }); });
    outside_clean("toggle_group 不越界");

    int page = 3;
    d.idle([&]() { blank([&]() { ui.pagination(&page, 20, box); }); });
    outside_clean("pagination 不越界");

    d.idle([&]() { blank([&]() { ui.empty_state("空的", "没有内容", box); }); });
    outside_clean("empty_state 不越界");
}

static void test_combobox_unicode_and_viewport() {
    Surface s(440, 340);
    Harness h(&s);
    Driver d{h.ui, 440, 340};
    auto& ui = h.ui;
    const Rect box(20, 20, 240, 36);
    int selected = -1;
    std::vector<std::string> items;
    for (int i = 0; i < 40; ++i) items.push_back("value " + std::to_string(i));
    auto draw = [&] { ui.combobox(items, &selected, box); };
    d.click(70, 35, draw);
    for (int i = 0; i < 39; ++i) d.key(aino::KEY_DOWN, draw);
    const uint64_t id = ui.impl->widget_id("combobox", box);
    check(ui.impl->flags[id * 131u + 2u] > 0, "combobox scrolls beyond the seventh row");
    d.key(aino::KEY_ENTER, draw);
    check(selected == 39, "combobox last visible keyboard choice retains the source index");
    d.click(70, 35, draw);
    d.type("a\xCC\x81" "b", draw);
    const float after_cluster = 44 + ui.text_width("a\xCC\x81", ui.theme().font_size, 400);
    d.click(after_cluster, 75, draw);
    d.type("X", draw);
    check(ui.impl->strings[id] == "a\xCC\x81" "Xb", "combobox mouse caret converts codepoints to grapheme units");
    d.key(aino::KEY_ESC, draw);
    check(!ui.impl->gate_next && ui.impl->defer.empty(), "combobox dismissal leaves no stale popup gate or draw callback");
}

static void test_popup_modality_and_disabled_popover() {
    Surface s(420, 300);
    Harness h(&s);
    Driver d{h.ui, 420, 300};
    auto& ui = h.ui;
    const Rect box(20, 20, 180, 32);
    auto bar = [&] { ui.menubar({"File", "Edit"}, {{"one", "two"}, {"copy", "paste"}}, box); };
    d.click(45, 35, bar);
    d.click(45, 35, bar);
    d.move(350, 250, bar);
    for (int i = 0; i < 60; ++i) d.idle(bar);
    const auto bar_id = ui.impl->widget_id("menubar", box);
    check(ui.impl->anim[bar_id * 97u] == 0, "closed menubar has no stuck mouse-focus highlight");

    bool open = true;
    int calls = 0;
    auto popover = [&] { ui.popover("Details", &open, box, {100, 60}, [&](const Rect&) { ++calls; }, aino::Style().off()); };
    d.idle(popover);
    check(!open && calls == 0 && !ui.impl->gate_next, "disabling an open popover closes its interaction and callback");

    auto context = [&] { ui.context_menu({0, 0, 420, 300}, {"one", "two", "three"}, nullptr); };
    d.right_click(250, 255, context);
    const auto menu_bounds = ui.impl->gate_next_allow[ui.impl->gate_next_allow_n - 1];
    check(menu_bounds.bottom() < 255 && menu_bounds.h == 80,
          "short context menu opens fully above instead of collapsing to one row below");
}

int main() {
    std::printf("== 复合组件行为断言 ==\n");
    test_toggle();
    test_toggle_group();
    test_button_group();
    test_input_group();
    test_otp();
    test_field();
    test_item();
    test_pagination();
    test_calendar();
    test_popover();
    test_alert_dialog();
    test_drawer();
    test_context_menu();
    test_combobox();
    test_split_pane();
    test_menubar();
    test_aspect_rect();
    test_hover_card();
    test_no_overflow();
    test_keyboard_focus();
    test_keyboard_focus_indicators();
    test_sidebar_and_overlay_keyboard();
    test_grapheme_boundaries();
    test_textarea_tab_navigation();
    test_combobox_unicode_and_viewport();
    test_popup_modality_and_disabled_popover();
    std::printf("=== 通过 %d 项，失败 %d 项 ===\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
