// =============================================================================
//  阴影与文字像素回归：阴影峰值和衰减、换行、墨迹边界、DirectWrite 合成。
//  构建：python tools/cl_one.py tools/probe/shadow_text_probe.cpp build/shadow_text_probe.exe
// =============================================================================
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using aino::Color;
using aino::Rect;
using aino::Style;
using aino::Ui;
using aino::Vec2;

static int g_pass = 0, g_fail = 0;
static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; }
    else { ++g_fail; std::printf("  FAIL  %s\n", what); }
}

static const float W = 720.0f, H = 520.0f;

struct Harness {
    Ui ui;
    aino::detail::GdiTextRenderer tr;
    aino::detail::DirectWriteTextRenderer dw;
    aino::Canvas cv;
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;

    explicit Harness(bool directwrite = false) {
        // DIB 与 Canvas 共享像素内存，同时满足 GDI 的 DC 绘制和直接像素检查。
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth       = int(W);
        bmi.bmiHeader.biHeight      = -int(H);        // 负 = top-down
        bmi.bmiHeader.biPlanes      = 1;
        bmi.bmiHeader.biBitCount    = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        HDC screen = GetDC(nullptr);
        dc  = CreateCompatibleDC(screen);
        void* bits = nullptr;
        bmp = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        SelectObject(dc, bmp);
        ReleaseDC(nullptr, screen);

        cv.px = reinterpret_cast<uint8_t*>(bits);
        cv.w = int(W);
        cv.h = int(H);
        cv.stride = int(W) * 4;
        cv.platform_dc = dc;

        aino::TextRenderer* renderer = directwrite ? static_cast<aino::TextRenderer*>(&dw) : &tr;
        renderer->init(1.0f, "", "");
        ui.begin_frame(W, H, 1.0f / 60.0f, 1.0f);
        ui.impl->canvas = &cv;
        ui.impl->text = renderer;
    }
    ~Harness() {
        dw.release(); tr.release();
        if (dc)  DeleteDC(dc);
        if (bmp) DeleteObject(bmp);
    }

    Color px(int x, int y) const {
        const uint8_t* p = cv.px + size_t(y) * size_t(cv.stride) + size_t(x) * 4u;
        return Color(p[aino::detail::CH_R], p[aino::detail::CH_G], p[aino::detail::CH_B], p[aino::detail::CH_A]);
    }
    // 黑阴影压在纯白上：像素值 = 255*(1-a/255)，反推有效 alpha
    int alpha_at(int x, int y) const { return 255 - int(px(x, y).r); }
};

// -----------------------------------------------------------------------------
//  1. 阴影：峰值不许超过传入的 alpha，且必须随距离单调衰减
// -----------------------------------------------------------------------------
static void test_shadow() {
    std::printf("== 阴影（距离场衰减）==\n");
    Harness h;
    h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);

    const Rect box(160, 120, 260, 150);
    const float blur = 22.0f, dy = 8.0f;
    const int nominal = 46;                       // 和 dialog 的实际参数一致
    h.ui.drop_shadow(box, 8.0f, blur, Color(0, 0, 0, nominal), dy);

    // 沿盒子中线向外采样 alpha 剖面。
    const int y = int(box.cy() + dy);
    int peak = 0;
    int prev = 1 << 20;
    bool mono = true;
    std::printf("  离边缘像素: alpha 剖面  ");
    for (int d = 0; d <= int(blur); ++d) {
        const int x = int(box.x) - 1 - d;
        const int a = h.alpha_at(x, y);
        std::printf("%d:%d ", d, a);
        if (a > peak) peak = a;
        if (a > prev + 1) mono = false;
        prev = a;
    }
    std::printf("\n");
    std::printf("  峰值 alpha = %d（传入 %d）\n", peak, nominal);

    check(peak <= nominal, "阴影峰值不得超过调用方传入的 alpha");
    check(mono, "阴影必须随距离单调衰减（不能出现脏环）");
    // 高斯语义下轮廓处的覆盖率是 0.5，拖尾要铺到约 1.35×blur 才归零
    // （Figma 的 blur 就是高斯 σ = blur/2）。所以判"完全透明"的点取 1.4×blur。
    check(h.alpha_at(int(box.x) - 1 - int(blur * 1.4f) - 2, y) == 0,
          "1.4×blur 之外必须完全透明（高斯拖尾）");
    check(peak >= 12, "阴影又不能太弱到看不见");
}

// -----------------------------------------------------------------------------
//  2. 文本：\n 生效、按宽换行生效、且墨迹不越过内边距
// -----------------------------------------------------------------------------
static void test_text_wrap() {
    std::printf("== 文本换行与裁剪 ==\n");

    // --- 2a. '\n' 一定要换行 ---
    {
        Harness h;
        h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);
        h.ui.label("第一行\n第二行", Rect(20, 20, 300, 60), Style().left().top().font(14.0f));
        auto row_has_ink = [&](int y) {
            for (int x = 20; x < 300; ++x) if (h.px(x, y).r < 200) return true;
            return false;
        };
        int rows = 0;
        for (int y = 20; y < 80; ++y) if (row_has_ink(y)) ++rows;
        std::printf("  '\\n' 两行文字占 %d 个像素行\n", rows);
        check(rows >= 16, "'\\n' 必须产生两行（旧实现会画成一行）");
        check(rows < 44, "两行不该超过两行的高度");
    }

    // --- 2b. dialog 正文：长文必须换行，且不许爬出内边距 ---
    {
        Harness h;
        h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);
        bool open = true;
        const Rect box(40.0f, 40.0f, 420.0f, 240.0f);
        const float pad = 24.0f;
        const std::string body =
            "删除后无法恢复。这个对话框的遮罩、面板、关闭按钮都由 dialog() 负责，"
            "下面两个按钮是调用方画的 —— 正文一长就必须自己折行，"
            "否则会一直向右爬出面板，压在半透明遮罩上。";
        h.ui.dialog("确认删除", body, &open, box, Style().padding(pad));
        h.ui.end_frame();

        const int y0 = int(box.y + pad) + 30, y1 = int(box.bottom() - pad);
        auto ink = [&](int x, int y) { return h.px(x, y).r < 205; };

        int ink_rows = 0, max_ink_x = -1;
        for (int y = y0; y < y1; ++y) {
            bool any = false;
            for (int x = int(box.x); x < int(box.right()); ++x)
                if (ink(x, y)) { any = true; if (x > max_ink_x) max_ink_x = x; }
            if (any) ++ink_rows;
        }
        const int limit = int(box.right() - pad);   // 正文列的右边界
        std::printf("  正文墨迹行数 %d，最右墨迹 x=%d（正文列右界 %d）\n", ink_rows, max_ink_x, limit);

        check(ink_rows >= 30, "长正文必须折成多行（旧实现只有一行）");
        check(max_ink_x <= limit, "正文墨迹不得越过内边距右界（横向溢出的根因）");
        check(max_ink_x >= 0, "正文确实画出来了");

        // 对话框不铺整屏遮罩，面板外相对白底的变暗量仅来自投影。
        const int a_just = h.alpha_at(int(box.right()) + 3, int(box.cy()));
        const int a_far  = h.alpha_at(int(box.right()) + 34, int(box.cy()));
        std::printf("  面板右侧变暗量：+3px=%d，+34px=%d\n", a_just, a_far);
        // +34px 仍在高斯投影拖尾内，仅要求明显变淡。
        check(a_far < a_just && a_far <= 40, "影子随距离变淡，34px 处已经很浅");
        check(a_just <= 120, "面板右侧不该叠出深色脏边（旧实现这里会接近 255）");
        check(a_just > 8, "面板右侧确实有影子（不能淡到没有）");
    }

    // --- 2c. 单行文字 ---
    {
        Harness h;
        h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);
        h.ui.label("短", Rect(20, 20, 300, 60), Style().left().top().font(14.0f));
        int rows = 0;
        for (int y = 20; y < 80; ++y) {
            for (int x = 20; x < 300; ++x) if (h.px(x, y).r < 200) { ++rows; break; }
        }
        std::printf("  单行文字占 %d 个像素行\n", rows);
        check(rows >= 8 && rows <= 20, "单行文字应只占一行");
    }
}

// -----------------------------------------------------------------------------
//  3. nav_item：点击能返回 true，选中态会画底色
// -----------------------------------------------------------------------------
static void test_nav_item() {
    std::printf("== nav_item ==\n");
    Harness h;
    h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);
    const Rect item(20, 20, 200, 34);

    h.ui.impl->input.mouse = Vec2(item.cx(), item.cy());
    h.ui.impl->input.down[0] = true;
    h.ui.impl->input.pressed[0] = true;
    h.ui.nav_item("概览", true, item);
    // 点击在同一控件内按下并抬起后生效。
    h.ui.impl->input.down[0] = false;
    h.ui.impl->input.released[0] = true;
    const bool clicked = h.ui.nav_item("概览", true, item);
    check(clicked, "nav_item 按下再抬起应返回 true");

    // 选中态：盒子左侧（竖条）与中部（底色）都不该是纯白
    const bool bar = h.px(int(item.x) + 4, int(item.cy())).r < 250;
    check(bar, "选中态应画出左侧指示条");
}

static void test_clipped_focus_rings() {
    Harness h;
    Ui& ui = h.ui;
    const Rect box(40, 50, 120, 36);
    std::string value;
    for (float scale : {1.0f, 1.25f, 1.5f, 2.0f}) {
        ui.impl->scale = scale;
        const auto blue_at = [&](float x, float y) {
            const Color p = h.px(int(x * scale), int(y * scale));
            return int(p.b) - int(p.r) > 15;
        };
        const auto focus = [&](uint64_t id) {
            ui.impl->focus = reinterpret_cast<void*>(static_cast<uintptr_t>(id));
            ui.impl->focus_id = id;
            ui.impl->focus_by_mouse = false;
        };
        for (bool input : {false, true}) {
            ui.clear(Color::white());
            const uint64_t id = input
                ? ui.impl->widget_id("input", box, 0, uint64_t(reinterpret_cast<uintptr_t>(&value)))
                : ui.impl->widget_id("navitem", box, aino::detail::hash_string(""));
            focus(id);
            ui.push_clip(Rect(40, 40, 120, 60));
            if (input) ui.input(&value, box);
            else ui.nav_item("", false, box);
            ui.pop_clip();
            check(blue_at(42, 68) && blue_at(158, 68) &&
                  blue_at(100, 52) && blue_at(100, 84),
                  "focus ring remains complete inside a tight clip at each DPI");
            check(!blue_at(39, 68) && !blue_at(161, 68),
                  "focus ring does not escape its clip");
        }

        ui.clear(Color::white());
        focus(ui.impl->widget_id("navitem", box, aino::detail::hash_string("")));
        ui.push_clip(Rect(40, 60, 120, 40));
        ui.nav_item("", false, box);
        ui.pop_clip();
        check(!blue_at(100, 60) && blue_at(100, 84),
              "partially scrolled-out item remains clipped instead of drawing a false edge");
    }
}

// -----------------------------------------------------------------------------
//  4. text_height / alert_height：验证测量高度足以容纳实际墨迹。
// -----------------------------------------------------------------------------
static void test_measured_height() {
    std::printf("== text_height / alert_height ==\n");

    Style st;
    st.font_size = 14.0f;
    st.wrap = true;

    // --- 4a. 折行文本：量出来 vs 画出来 ---
    {
        Harness h;
        h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);
        const float w = 300.0f;
        const std::string s =
            "这是一段需要折行的长文本，用来验证 text_height 量出来的高度和实际画出来的"
            "墨迹高度是否一致 —— 差太多的话，调用方按它留的高度就会裁字。";
        const float th = h.ui.text_height(s, w, st);
        const float lh = h.ui.line_height(14.0f);

        h.ui.label(s, Rect(20, 20, w, 400), Style().font(14.0f).left().top().wrap_text());
        int first = -1, last = -1;
        for (int y = 20; y < 420; ++y) {
            bool any = false;
            for (int x = 20; x < int(20 + w); ++x) if (h.px(x, y).r < 205) { any = true; break; }
            if (any) { if (first < 0) first = y; last = y; }
        }
        const int ink_h = last - first + 1;
        std::printf("  text_height=%.1f 行高=%.1f 墨迹高=%d（约 %.1f 行）\n",
                    th, lh, ink_h, th / lh);
        check(th > lh * 2.5f, "长文本必须量出多行高度");
        check(ink_h <= th + 2.0f, "墨迹高度不得超过 text_height（否则调用方留不够）");
        // 字形不填满行盒，但总墨迹高度与测量高度的差距应小于一行。
        check(ink_h >= th - lh, "墨迹不该比 text_height 矮整整一行以上");
    }

    // --- 4b. '\n' 的行数与高度成正比 ---
    {
        Harness h;
        const float lh = h.ui.line_height(14.0f);
        const float t3 = h.ui.text_height("甲\n乙\n丙", 300.0f, Style().font(14.0f));
        std::printf("  3 个逻辑行 = %.1f（行高 %.1f）\n", t3, lh);
        check(std::fabs(t3 - 3.0f * lh) < 0.7f, "3 个逻辑行应量出 3 倍行高");
    }

    // --- 4c. alert_height 给的高度必须刚好放得下正文 ---
    {
        // 几何必须跟实现同源：内边距读 detail::kAlertPad，符号直径是 fs + 3
        const float fs = 14.0f, pad = aino::detail::kAlertPad, d = fs + 3.0f;
        const std::string title = "删除后无法恢复";
        const std::string body =
            "这条提示条的正文会按宽度自动折行，所以高度必须能量出来 —— "
            "拍一个 74 上去，正文一折行就会被裁掉。";

        auto last_ink_row = [&](float box_h) {
            Harness h;
            h.ui.fill_rect(Rect(0, 0, W, H), Color(255, 255, 255), 0.0f);
            const Rect box(40.0f, 40.0f, 420.0f, box_h);
            h.ui.alert(title, body, box);
            const int tx = int(box.x + pad + d + 9.0f);
            const int tw = int(box.w - pad * 2.0f - d - 9.0f);
            int last = -1;
            for (int y = int(box.y); y < int(box.bottom()); ++y) {
                for (int x = tx; x < tx + tw; ++x) {
                    if (h.px(x, y).r < 205) { last = y; break; }
                }
            }
            return last;
        };

        Harness hm;
        const float H_ok = hm.ui.alert_height(title, body, 420.0f, Style().font(fs));
        const int box_lo = int(40.0f + H_ok - pad);          // 正文允许画到的下界
        const int ink_ok = last_ink_row(H_ok);
        std::printf("  alert_height=%.1f，账算高度下最后墨迹行=%d（下界 %d）\n",
                    H_ok, ink_ok, box_lo - 1);
        check(H_ok > 74.0f, "折行正文需要的高度应大于拍脑袋的 74");
        check(ink_ok >= 0 && ink_ok <= box_lo - 1, "按 alert_height 给高度，正文必须完整放得下");

        const int ink_small = last_ink_row(H_ok - 14.0f);
        const int small_lo = int(40.0f + (H_ok - 14.0f) - pad);
        std::printf("  故意少给 14px 后最后墨迹行=%d（正文框底 %d → 被裁到底）\n",
                    ink_small, small_lo);
        check(ink_small < ink_ok, "少给高度时正文会被截短");
        check(ink_small >= small_lo - 2, "被裁的墨迹会一直顶到正文框底部（不是自然结束）");
    }
}

static void test_directwrite() {
    Harness h(true);
    const std::string text = "Fgy 中文 Gallery 0123456789";
    const Rect clip(20, 20, 300, 60);
    for (float scale : {1.f, 1.25f, 1.5f, 2.f}) {
        const float size = 13.f * scale;
        const float a = h.dw.measure("Gallery", size, 400);
        const float b = h.dw.measure("Gallery", size + .25f, 400);
        check(b > a && std::fabs(b / a - (size + .25f) / size) < .002f,
              "DirectWrite 保留小数字号及自然步进，不能静默退回整数 GDI");
        h.ui.clear(Color(255, 255, 255));
        h.dw.draw(h.cv, text, 20.25f, 20.5f, size, 400, Color(0, 0, 0), clip);
        std::vector<uint8_t> opaque(h.cv.px, h.cv.px + h.cv.stride * h.cv.h);
        h.ui.clear(Color(255, 255, 255));
        h.dw.draw(h.cv, text, 20.25f, 20.5f, size, 400, Color(0, 0, 0, 128), clip);
        int ink = 0, outside = 0, alpha_error = 0;
        for (int y = 0; y < h.cv.h; ++y) for (int x = 0; x < h.cv.w; ++x) {
            const size_t offset = size_t(y) * h.cv.stride + x * 4;
            const bool inside = clip.contains({float(x), float(y)});
            for (int ch = 0; ch < 3; ++ch) {
                const int full = opaque[offset + ch], actual = h.cv.px[offset + ch];
                const int expected = (full * 128 + 255 * 127 + 127) / 255;
                if (full < 230) ++ink;
                if (!inside && (full != 255 || actual != 255)) ++outside;
                alpha_error = std::max(alpha_error, std::abs(expected - actual));
            }
        }
        check(ink > 100, "不同 DPI 下中文和英文实际产生墨迹");
        check(outside == 0, "不透明和半透明文字的实际像素不能越过布局边界");
        check(alpha_error <= 1, "半透明文字按实际背景正确合成，与不透明参考逐像素一致");
    }
    h.ui.clear(Color(30, 30, 32));
    h.cv.set_clip(70, 70, 190, 150);
    h.dw.draw_rot(h.cv, "中文 Fgy", 130, 110, 24.5f, 600, Color(255, 255, 255, 180), Rect(0, 0, -1, -1), 23);
    int rotated = 0, escaped = 0;
    for (int y = 0; y < h.cv.h; ++y) for (int x = 0; x < h.cv.w; ++x) {
        const auto pixel = h.px(x, y);
        const bool changed = pixel.r != 30 || pixel.g != 30 || pixel.b != 32;
        if (changed) ++rotated;
        if (changed && (x < 70 || x >= 190 || y < 70 || y >= 150)) ++escaped;
    }
    check(rotated > 100 && escaped == 0, "深色背景旋转文字可见，并尊重 Canvas 裁剪区");
    h.cv.clipped = false;
    const float mono_i = h.dw.measure_mono("iiii", 19.5f, 400);
    check(std::fabs(mono_i - h.dw.measure_mono("WWWW", 19.5f, 400)) < .01f,
          "代码文字保持等宽");
    std::vector<float> caret;
    h.dw.caret_positions("A中😀Z", 19.5f, 400, caret);
    check(caret.size() == 5 && std::fabs(caret.back() - h.dw.measure("A中😀Z", 19.5f, 400)) < .01f,
          "UTF-16 代理对对应单个码点，光标末端与排版宽度一致");
    h.dw.reconfigure(1.25f, "Segoe UI", "Consolas");
    check(h.dw.measure(text, 16.25f, 400) > 0, "重新配置字体与 DPI 后缓存可重建");
    wchar_t windows[MAX_PATH]{};
    if (GetWindowsDirectoryW(windows, MAX_PATH)) {
        const std::wstring path = std::wstring(windows) + L"\\Fonts\\segoeui.ttf";
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
            aino::detail::DirectWriteTextRenderer custom(aino::detail::from_wide(path));
            custom.init(1, "Segoe UI", "Consolas");
            const float a = custom.measure("Gallery", 19.5f, 400);
            const float b = custom.measure("Gallery", 19.75f, 400);
            check(a > 0 && b > a && std::fabs(b / a - 19.75f / 19.5f) < .002f,
                  "私有字体集合使用 DirectWrite 小数排版");
            custom.draw(h.cv, "Private 字体", 20, 100, 19.5f, 400, Color(240, 240, 240), Rect(0, 0, W, H));
        }
    }
    aino::detail::DirectWriteTextRenderer missing("aino-missing-font-file.ttf");
    missing.init(1, "Segoe UI", "Consolas");
    aino::detail::GdiTextRenderer fallback;
    fallback.init(1, "Segoe UI", "Consolas");
    check(missing.measure(text, 19.5f, 400) == fallback.measure(text, 19.5f, 400),
          "私有字体加载失败时保留原有 GDI 兼容路径");
    fallback.release();
}

static void test_cached_directwrite_pixels() {
    Harness h(true);
    const std::string text = "Cache é 中文 العربية";
    for (float size : {13.f, 16.25f, 19.5f, 26.f})
        for (bool dark : {false, true}) {
            for (int variant = 0; variant < 4; ++variant) {
                const auto background = dark ? Color(28, 28, 30) : Color(245, 245, 247);
                const auto foreground = dark ? Color(240, 240, 240, variant & 1 ? 143 : 255)
                                             : Color(20, 20, 20, variant & 1 ? 143 : 255);
                const Rect clip = variant & 2 ? Rect(30, 22, 160, 25) : Rect(0, 0, W, H);
                h.cv.clear(background);
                h.dw.draw(h.cv, text, 20.25f, 20.5f, size, 400, foreground, clip);
                GdiFlush();
                const std::vector<uint8_t> first(h.cv.px, h.cv.px + size_t(h.cv.stride) * h.cv.h);
                // The second paint admits; the third exercises the actual hit.
                for (int pass = 0; pass < 2; ++pass) {
                    h.cv.clear(background);
                    h.dw.draw(h.cv, text, 20.25f, 20.5f, size, 400, foreground, clip);
                    GdiFlush();
                    check(std::memcmp(first.data(), h.cv.px, first.size()) == 0,
                          "cached DirectWrite preserves exact cold pixels, alpha, subpixels and clipping");
                }
            }
        }
}

int main() {
    test_shadow();
    test_text_wrap();
    test_nav_item();
    test_clipped_focus_rings();
    test_measured_height();
    test_directwrite();
    test_cached_directwrite_pixels();
    std::printf("\n通过 %d 项，失败 %d 项\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
