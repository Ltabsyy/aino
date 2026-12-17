// 光栅化等价性测试：把优化后的 raster_rrect / raster_rrect_stroke / clear
// 与"朴素参考实现"（逐像素 4 倍子采样，就是优化前的算法）逐像素比对。
//
// 这是优化这类代码唯一靠谱的验证方式 —— 不看图，直接把新旧算法的输出
// 拉到同一块内存里对差；只要有任何一个像素差的绝对值 > 1，就算失败。
//
// 覆盖：r=0 的普通矩形、各种圆角半径、亚像素坐标、随机尺寸、
//       1px / 2px / 0.5px 描边、描边宽度 >= 半径的退化情形。
#define AINO_IMPLEMENTATION
#include "../../aino.hpp"

#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace aino;
using namespace aino::detail;

static int g_pass = 0, g_fail = 0, g_worst = 0;

// ---------------------------------------------------------------------------
// 逐像素参考实现：独立计算圆角扫描线，避免复用被测的几何快路径。
// ---------------------------------------------------------------------------
static Span ref_rrect_span(float y, const Rect& r, float rad) {
    if (r.w <= 0 || r.h <= 0 || y < r.y || y > r.bottom())
        return {1.0f, 0.0f};
    rad = std::max(0.0f, std::min(rad, std::min(r.w, r.h) * 0.5f));
    const float dy = std::max({r.y + rad - y, y - (r.bottom() - rad), 0.0f});
    const float inset = rad - std::sqrt(std::max(0.0f, rad * rad - dy * dy));
    return {r.x + inset, r.right() - inset};
}

static void ref_rrect(Canvas& cv, const Rect& r, const Color& c, float rad) {
    int y0 = (int)std::floor(r.y), y1 = (int)std::ceil(r.bottom());
    for (int py = y0; py < y1; ++py) {
        float xls[AINO_SS], xrs[AINO_SS];
        float mn = 1e9f, mx = -1e9f;
        for (int s = 0; s < AINO_SS; ++s) {
            float sy = float(py) + (float(s) + 0.5f) / float(AINO_SS);
            Span sp = ref_rrect_span(sy, r, rad);
            xls[s] = sp.xl; xrs[s] = sp.xr;
            mn = std::min(mn, sp.xl); mx = std::max(mx, sp.xr);
        }
        if (mx <= mn) continue;
        int px0 = std::max(int(std::floor(mn)), 0);
        int px1 = std::min(int(std::ceil(mx)), cv.w);
        for (int x = px0; x < px1; ++x) {
            float cov = 0.0f;
            for (int s = 0; s < AINO_SS; ++s) {
                float a = float(x), b = float(x + 1);
                float ov = std::min(b, xrs[s]) - std::max(a, xls[s]);
                if (ov > 0.0f) cov += ov;
            }
            cov *= (1.0f / float(AINO_SS));
            if (cov > 0.0005f) cv.blend(x, py, c, clampf(cov, 0.0f, 1.0f));
        }
    }
}

static void ref_stroke(Canvas& cv, const Rect& r, const Color& c, float rad, float width) {
    float w = std::max(width, 0.5f);
    Rect inner = r.inset(w);
    const float outer_rad = std::max(0.0f, std::min(rad, std::min(r.w, r.h) * 0.5f));
    float inner_rad = std::max(0.0f, outer_rad - w);
    int y0 = (int)std::floor(r.y), y1 = (int)std::ceil(r.bottom());
    for (int py = y0; py < y1; ++py) {
        float ol[AINO_SS], orr[AINO_SS], il[AINO_SS], irr[AINO_SS];
        float mn = 1e9f, mx = -1e9f;
        for (int s = 0; s < AINO_SS; ++s) {
            float sy = float(py) + (float(s) + 0.5f) / float(AINO_SS);
            Span so = ref_rrect_span(sy, r, outer_rad);
            Span si = ref_rrect_span(sy, inner, inner_rad);
            ol[s] = so.xl; orr[s] = so.xr; il[s] = si.xl; irr[s] = si.xr;
            mn = std::min(mn, so.xl); mx = std::max(mx, so.xr);
        }
        if (mx <= mn) continue;
        int px0 = std::max(int(std::floor(mn)), 0);
        int px1 = std::min(int(std::ceil(mx)), cv.w);
        for (int x = px0; x < px1; ++x) {
            float co = 0.0f, ci = 0.0f;
            for (int s = 0; s < AINO_SS; ++s) {
                float a = float(x), b = float(x + 1);
                float ovo = std::min(b, orr[s]) - std::max(a, ol[s]);
                if (ovo > 0.0f) co += ovo;
                float ovi = std::min(b, irr[s]) - std::max(a, il[s]);
                if (ovi > 0.0f) ci += ovi;
            }
            co *= (1.0f / float(AINO_SS));
            ci *= (1.0f / float(AINO_SS));
            float cov = clampf(co, 0.0f, 1.0f) - clampf(ci, 0.0f, 1.0f);
            if (cov > 0.0005f) cv.blend(x, py, c, cov);
        }
    }
}

// 多边形填充的朴素参考实现（与优化前逐字一致）
static void ref_poly(Canvas& cv, const std::vector<Vec2>& pts, const Color& c) {
    const size_t n = pts.size();
    if (n < 3 || c.a == 0) return;
    float ymin = pts[0].y, ymax = pts[0].y;
    for (size_t i = 1; i < n; ++i) { ymin = std::min(ymin, pts[i].y); ymax = std::max(ymax, pts[i].y); }
    const int y0 = std::max(0, int(std::floor(ymin)));
    const int y1 = std::min(cv.h, int(std::ceil(ymax)) + 1);
    if (y1 <= y0) return;
    std::vector<float> xs;
    std::vector<Vec2>  spans;
    std::vector<float> cov;
    for (int py = y0; py < y1; ++py) {
        spans.clear();
        float mn = 1e9f, mx = -1e9f;
        for (int s = 0; s < AINO_SS; ++s) {
            const float sy = float(py) + (float(s) + 0.5f) / float(AINO_SS);
            xs.clear();
            for (size_t i = 0; i < n; ++i) {
                const Vec2& a = pts[i];
                const Vec2& b = pts[(i + 1) % n];
                if ((a.y <= sy && b.y > sy) || (b.y <= sy && a.y > sy)) {
                    const float t = (sy - a.y) / (b.y - a.y);
                    xs.push_back(a.x + t * (b.x - a.x));
                }
            }
            if (xs.size() < 2) continue;
            std::sort(xs.begin(), xs.end());
            for (size_t k = 0; k + 1 < xs.size(); k += 2) {
                if (xs[k + 1] <= xs[k]) continue;
                spans.push_back(Vec2(xs[k], xs[k + 1]));
                mn = std::min(mn, xs[k]); mx = std::max(mx, xs[k + 1]);
            }
        }
        if (mx <= mn) continue;
        const int px0 = std::max(0, int(std::floor(mn)));
        const int px1 = std::min(cv.w, int(std::ceil(mx)));
        if (px1 <= px0) continue;
        cov.assign(size_t(px1 - px0), 0.0f);
        for (const Vec2& sp : spans) {
            for (int x = px0; x < px1; ++x) {
                const float ov = std::min(float(x + 1), sp.y) - std::max(float(x), sp.x);
                if (ov > 0.0f) cov[size_t(x - px0)] += ov;
            }
        }
        const float inv = 1.0f / float(AINO_SS);
        for (int x = px0; x < px1; ++x) {
            const float v = cov[size_t(x - px0)] * inv;
            if (v > 0.0005f) cv.blend(x, py, c, clampf(v, 0.0f, 1.0f));
        }
    }
}

// ---------------------------------------------------------------------------
static int compare(const char* what, const Canvas& a, const Canvas& b, int W, int H) {
    int worst = 0, bad = 0;
    int fx = -1, fy = -1, fr = 0, fg2 = 0;
    for (int y = 0; y < H; ++y) {
        const uint8_t* pa = a.px + size_t(y) * size_t(a.stride);
        const uint8_t* pb = b.px + size_t(y) * size_t(b.stride);
        for (int x = 0; x < W * 4; ++x) {
            int d = std::abs(int(pa[x]) - int(pb[x]));
            if (d > worst) worst = d;
            if (d > 1) {
                ++bad;
                if (fx < 0) {
                    fx = (x / 4); fy = y; fr = pa[(x / 4) * 4 + 1];
                    fg2 = pb[(x / 4) * 4 + 1];
                }
            }
        }
    }
    if (worst > g_worst) g_worst = worst;
    if (bad) {
        ++g_fail;
        std::printf("  [FAIL] %-34s 最大差 %3d 像素@(%d,%d) ref.g=%d opt.g=%d\n",
                    what, worst, fx, fy, fr, fg2);
    } else { ++g_pass; }
    return worst;
}

struct Buf {
    std::vector<uint8_t> mem;
    Canvas cv{};
    Buf(int w, int h) : mem(size_t(w) * size_t(h) * 4u, 0) {
        cv.px = mem.data(); cv.w = w; cv.h = h; cv.stride = w * 4;
    }
    void reset() { std::fill(mem.begin(), mem.end(), uint8_t(0)); }
};

// 同一组 UI 调用分别直接绘制、录制重放，覆盖双向滚动、局部变化和 72 行边界。
static void test_incremental_paint() {
    struct Ink : TextRenderer {
        void init(float, const std::string&, const std::string&) override {}
        void release() override {}
        float measure(const std::string& s, float, int) override { return float(s.size()) * 6; }
        float ascent(float, int) override { return 10; }
        float line_height(float, int) override { return 14; }
        void draw(Canvas& cv, const std::string& s, float x, float y, float, int,
                  const Color& c, const Rect& clip) override {
            for (char ch : s) {
                const Rect ink = Rect(x, y, 4, float(7 + ch % 6)).intersect(clip);
                for (int row = int(ink.y); row < int(ink.bottom()); ++row)
                    cv.blend_row(row, int(ink.x), int(ink.right()), c);
                x += 6;
            }
        }
    } ink;
    constexpr int w = 155, h = 211;
    const Rect viewport(5, 11, 144, 190);
    Buf reference(w, h), actual(w + 5, h), band(w, paint_band_rows);
    actual.cv.w = w; // 行尾留有填充，不能用宽度替代 stride。
    auto page = [&](Canvas& cv, PaintList* list, int offset, int edit) {
        Ui ui;
        ui.impl->canvas = &cv;
        ui.impl->text = &ink;
        ui.impl->paint_list = list;
        ui.begin_frame(float(w), float(h), .016f, 1);
        ui.clear(Color::hex(0xf5f5f7));
        ui.push_clip(viewport);
        for (int i = 0; i < 14; ++i) {
            const float y = 13.f + i * 27 - offset;
            ui.fill_rect({8, y, 119, 25}, Color(70, 100, 155, 122), 6);
            ui.draw_text(i == edit ? "changed" : std::to_string(i), {15, y + 5, 90, 14},
                         Color::black(), Style().font(12).left().top());
        }
        ui.pop_clip();
        ui.fill_rect({139, 14.f + offset / 2, 5, 25}, Color::black(), 2);
        ui.end_frame();
        if (list) list->add_scroll(viewport, float(offset), 15);
    };
    PaintList previous;
    int old_offset = 0;
    for (int offset : {0, 19, 56, 30, 30, 0}) {
        PaintList now;
        const int edit = offset == 30 ? 4 : -1;
        page(reference.cv, nullptr, offset, edit);
        page(actual.cv, &now, offset, edit);
        const bool first = previous.ops.empty();
        const auto damage = paint_damage(first ? nullptr : &previous, now, w, h);
        if (!first && (damage.dy != old_offset - offset || (offset == old_offset && damage.count))) {
            ++g_fail;
            std::printf("  [FAIL] scroll reuse %d -> %d, dy=%d regions=%d\n",
                        old_offset, offset, damage.dy, damage.count);
        }
        damage.move(actual.cv);
        for (int i = 0; i < damage.count; ++i) now.paint(actual.cv, ink, 0, damage.regions[i]);
        compare("incremental scroll", reference.cv, actual.cv, w, h);
        for (int y = 0; y < h; y += paint_band_rows) {
            const int rows = std::min(paint_band_rows, h - y);
            now.paint(band.cv, ink, y, Rect(0, float(y), w, float(rows)));
            Canvas slice = reference.cv;
            slice.px += size_t(y) * slice.stride;
            compare("band replay", slice, band.cv, w, rows);
        }
        previous = std::move(now);
        old_offset = offset;
    }
}

// textarea 的 overlay 滚动条画在正文区之外：滑块移动/淡出时正文仍可整数平移，
// 只补画旧、新滑块覆盖的窄条。逐帧与全量重绘对照，覆盖滚动条出现、移动、
// 淡出、重新出现和聚焦焦点环并存的情形。
static void test_textarea_scroll_paint() {
    struct Ink : TextRenderer {
        void init(float, const std::string&, const std::string&) override {}
        void release() override {}
        float measure(const std::string& s, float, int) override { return float(s.size()) * 6; }
        float ascent(float, int) override { return 10; }
        float line_height(float, int) override { return 14; }
        void draw(Canvas& cv, const std::string& s, float x, float y, float, int,
                  const Color& c, const Rect& clip) override {
            for (char ch : s) {
                const Rect ink = Rect(x, y, 4, float(7 + (ch % 6))).intersect(clip);
                for (int row = int(ink.y); row < int(ink.bottom()); ++row)
                    cv.blend_row(row, int(ink.x), int(ink.right()), c);
                x += 6;
            }
        }
    };
    Ink ink;
    constexpr int w = 340, h = 300;
    const Rect box(10, 10, 320, 280);
    std::string ref_text, act_text;
    for (int i = 0; i < 80; ++i) {
        const std::string line = "line " + std::to_string(i) + " abcdefghijklmnopqrstuvwxyz";
        ref_text += line; ref_text += '\n';
        act_text += line; act_text += '\n';
    }
    Buf reference(w, h), actual(w, h);
    Ui ref_ui, act_ui;
    ref_ui.impl->text = &ink;
    act_ui.impl->text = &ink;
    const Color bg = Color::hex(0xF5F5F7);
    struct InputState { float mx, my; bool down, pressed, released; float wheel; };
    auto draw_frame = [&](Ui& ui, Canvas& cv, PaintList* list, std::string& text,
                          const InputState& s) {
        ui.impl->canvas = &cv;
        ui.impl->paint_list = list;
        ui.begin_frame(float(w), float(h), 1.0f / 60.0f, 1.0f);
        ui.impl->input = Input{};
        ui.impl->input.mouse = {s.mx, s.my};
        ui.impl->input.down[0] = s.down;
        ui.impl->input.pressed[0] = s.pressed;
        ui.impl->input.released[0] = s.released;
        ui.impl->input.wheel = s.wheel;
        ui.clear(bg);
        ui.textarea(&text, box, Style().font(12).background(Color::hex(0xFFFFFF)));
        ui.end_frame();
    };
    PaintList previous;
    bool have_previous = false;
    auto step = [&](const char* what, InputState s, bool want_band) {
        PaintList now;
        draw_frame(ref_ui, reference.cv, nullptr, ref_text, s);
        draw_frame(act_ui, actual.cv, &now, act_text, s);
        const auto damage = paint_damage(have_previous ? &previous : nullptr, now, w, h);
        if (want_band && (!damage.dy || damage.count < 2)) {
            ++g_fail;
            std::printf("  [FAIL] textarea scroll %s: 未复用正文平移 (dy=%d regions=%d)\n",
                        what, damage.dy, damage.count);
        }
        damage.move(actual.cv);
        for (int i = 0; i < damage.count; ++i)
            now.paint(actual.cv, ink, 0, damage.regions[i]);
        compare(what, reference.cv, actual.cv, w, h);
        previous = std::move(now);
        have_previous = true;
    };
    const float cx = box.cx(), cy = box.cy();
    step("textarea scroll: idle", {cx, cy, false, false, false, 0}, false);
    step("textarea scroll: focus press", {box.x + 20, box.y + 24, true, true, false, 0}, false);
    step("textarea scroll: focus release", {box.x + 20, box.y + 24, false, false, true, 0}, false);
    step("textarea scroll: wheel appears", {cx, cy, false, false, false, -2}, false);
    step("textarea scroll: wheel moves thumb", {cx, cy, false, false, false, -2}, true);
    step("textarea scroll: wheel moves thumb 2", {cx, cy, false, false, false, -2}, true);
    step("textarea scroll: wheel moves thumb 3", {cx, cy, false, false, false, -2}, true);
    step("textarea scroll: fade frame", {cx, cy, false, false, false, 0}, false);
    step("textarea scroll: wheel during fade", {cx, cy, false, false, false, 2}, true);
    for (int i = 0; i < 60; ++i)
        step("textarea scroll: idle fade", {cx, cy, false, false, false, 0}, false);
    step("textarea scroll: wheel reappears", {cx, cy, false, false, false, -2}, false);
    step("textarea scroll: wheel moves again", {cx, cy, false, false, false, -2}, true);
}

// Independent inverse mapping, with no production copy/scanline shortcuts.
static void test_image_transform() {
    Image image;
    image.width = 1024; image.height = 32;
    image.pixels.resize(size_t(image.width) * image.height * 4);
    for (int y = 0; y < image.height; ++y) for (int x = 0; x < image.width; ++x) {
        auto* p = image.pixels.data() + (size_t(y) * image.width + x) * 4;
        p[0] = uint8_t((y & 1) ? 230 : 20);
        p[1] = uint8_t(x / 4); p[2] = 70; p[3] = uint8_t((x / 32) & 1 ? 160 : 255);
    }
    for (float angle : {0.0f, .02f, -.02f}) for (float scale : {1.0f, 1.00005f}) {
        Buf ref(1064, 80), actual(1064, 80);
        Ui ui;
        ui.impl->canvas = &actual.cv;
        ui.begin_frame(1064, 80, .016f, 1);
        Transform transform;
        transform.rotate = angle; transform.scale = scale; transform.origin = {20.5f, 20.5f};
        ui.push_transform(transform);
        const auto matrix = ui.impl->xf;
        const Rect box(20, 20, float(image.width), float(image.height));
        ui.draw_image(image, box);
        ui.pop_transform(); ui.end_frame();
        const double det = double(matrix.a) * matrix.d - double(matrix.b) * matrix.c;
        for (int y = 0; y < ref.cv.h; ++y) for (int x = 0; x < ref.cv.w; ++x) {
            const double px = x + .5 - matrix.e, py = y + .5 - matrix.f;
            const double u = (matrix.d * px - matrix.c * py) / det - box.x;
            const double v = (matrix.a * py - matrix.b * px) / det - box.y;
            if (u < 0 || u >= box.w || v < 0 || v >= box.h) continue;
            const double fx = std::clamp(u - .5, 0.0, double(image.width - 1));
            const double fy = std::clamp(v - .5, 0.0, double(image.height - 1));
            const int sx = int(fx), sy = int(fy);
            const double dx = fx - sx, dy = fy - sy;
            double sum[4] = {};
            for (int yy = 0; yy < 2; ++yy) for (int xx = 0; xx < 2; ++xx) {
                const auto* p = image.pixels.data() + (size_t(std::min(sy + yy, image.height - 1))
                    * image.width + std::min(sx + xx, image.width - 1)) * 4;
                const double a = (xx ? dx : 1 - dx) * (yy ? dy : 1 - dy) * p[3];
                sum[3] += a;
                for (int c = 0; c < 3; ++c) sum[c] += a * p[c];
            }
            if (sum[3] > 0) ref.cv.blend(x, y, Color(uint8_t(sum[0] / sum[3] + .5),
                uint8_t(sum[1] / sum[3] + .5), uint8_t(sum[2] / sum[3] + .5),
                uint8_t(std::min(255.0, sum[3] + .5))), 1);
        }
        char tag[100];
        std::snprintf(tag, sizeof(tag), "image rotation=%.3f scale=%.6f", angle, scale);
        compare(tag, ref.cv, actual.cv, ref.cv.w, ref.cv.h);
    }
}

static void test_line_scan() {
    Buf reference(300, 180), actual(300, 180);
    std::mt19937 random(518);
    for (int i = 0; i < 300; ++i) {
        reference.reset();
        actual.reset();
        const float x0 = float(int(random() % 500) - 100) + .25f;
        const float y0 = float(int(random() % 350) - 80) + .5f;
        const float x1 = i % 8 == 0 ? x0 : float(int(random() % 500) - 100) + .75f;
        const float y1 = i % 7 == 0 ? y0 : float(int(random() % 350) - 80) + .125f;
        const float width = i % 10 == 0 ? 0.f : float(random() % 120) / 10;
        const Color color(20, 120, 200, i % 2 ? 117 : 255);
        if (i % 3 == 0) {
            reference.cv.set_clip(30, 22, 240, 130);
            actual.cv.set_clip(30, 22, 240, 130);
        } else {
            reference.cv.clear_clip();
            actual.cv.clear_clip();
        }
        const float half = std::max(width, .5f) * .5f, extent = half + .5f;
        const int left = std::max(0, int(std::floor(std::min(x0, x1) - extent)));
        const int right = std::min(reference.cv.w, int(std::ceil(std::max(x0, x1) + extent)));
        const int top = std::max(0, int(std::floor(std::min(y0, y1) - extent)));
        const int bottom = std::min(reference.cv.h, int(std::ceil(std::max(y0, y1) + extent)));
        const float dx = x1 - x0, dy = y1 - y0, length2 = dx * dx + dy * dy;
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x) {
                const float px = x + .5f, py = y + .5f;
                const float t =
                    length2 > .0001f ? clampf(((px - x0) * dx + (py - y0) * dy) / length2, 0.f, 1.f) : 0;
                const float qx = x0 + dx * t, qy = y0 + dy * t;
                const float coverage =
                    clampf(half + .5f - std::sqrt((px - qx) * (px - qx) + (py - qy) * (py - qy)), 0.f, 1.f);
                if (coverage > .0005f)
                    reference.cv.blend(x, y, color, coverage);
            }
        raster_line(actual.cv, x0, y0, x1, y1, color, width);
        compare("line scan and clip", reference.cv, actual.cv, 300, 180);
    }
}

int main() {
    test_incremental_paint();
    test_textarea_scroll_paint();
    test_line_scan();
    test_image_transform();
    const int W = 140, H = 90;
    Buf A(W, H), B(W, H);
    std::mt19937 rng(20261016u);
    std::uniform_real_distribution<float> U(-4.0f, 120.0f);
    std::uniform_real_distribution<float> SZ(1.0f, 70.0f);
    const Color fg{ 32, 96, 200, 255 };      // 不透明
    const Color fg_aa{ 200, 40, 40, 128 };   // 半透明，走 blend 的混合分支

    std::printf("== raster_rrect 等价性 ==\n");
    const float rads[] = { 0.0f, 0.3f, 1.0f, 2.5f, 8.0f, 20.0f, 999.0f };
    int cases = 0;
    for (int i = 0; i < 400; ++i) {
        Rect r(U(rng), U(rng), SZ(rng), SZ(rng));
        float rad = rads[rng() % 7];
        const Color& c = (rng() % 4 == 0) ? fg_aa : fg;
        A.reset(); B.reset();
        ref_rrect(A.cv, r, c, rad);
        raster_rrect(B.cv, r, c, rad);
        char tag[96];
        std::snprintf(tag, sizeof(tag), "fill r=(%.2f,%.2f,%.2f,%.2f) rad=%.1f a=%d",
                      r.x, r.y, r.w, r.h, rad, c.a);
        compare(tag, A.cv, B.cv, W, H);
        ++cases;
    }
    std::printf("  填充用例 %d 个\n", cases);

    std::printf("== raster_rrect_stroke 等价性 ==\n");
    const float widths[] = { 0.0f, 0.5f, 0.8f, 1.0f, 1.5f, 2.0f, 3.0f, 8.0f, 40.0f };
    cases = 0;
    for (int i = 0; i < 500; ++i) {
        Rect r(U(rng), U(rng), SZ(rng), SZ(rng));
        float rad = rads[rng() % 7];
        float w = widths[rng() % 9];
        const Color& c = (rng() % 4 == 0) ? fg_aa : fg;
        A.reset(); B.reset();
        ref_stroke(A.cv, r, c, rad, w);
        raster_rrect_stroke(B.cv, r, c, rad, w);
        char tag[110];
        std::snprintf(tag, sizeof(tag), "stroke r=(%.2f,%.2f,%.2f,%.2f) rad=%.1f w=%.1f a=%d",
                      r.x, r.y, r.w, r.h, rad, w, c.a);
        compare(tag, A.cv, B.cv, W, H);
        ++cases;
    }
    std::printf("  描边用例 %d 个\n", cases);

    std::printf("== 裁剪区内的一致性（clipped） ==\n");
    cases = 0;
    for (int i = 0; i < 200; ++i) {
        Rect r(U(rng), U(rng), SZ(rng), SZ(rng));
        float rad = rads[rng() % 7];
        float w = widths[rng() % 9];
        A.reset(); B.reset();
        // 两边设置同样的裁剪区，验证快路径尊重裁剪
        A.cv.set_clip(31, 17, 110, 71);
        B.cv.set_clip(31, 17, 110, 71);
        ref_rrect(A.cv, r, fg, rad);
        raster_rrect(B.cv, r, fg, rad);
        A.cv.clear_clip(); B.cv.clear_clip();
        char t1[128];
        std::snprintf(t1, sizeof(t1), "clipped fill   r=(%.2f,%.2f,%.2f,%.2f) rad=%.1f", r.x, r.y, r.w, r.h, rad);
        compare(t1, A.cv, B.cv, W, H);
        A.reset(); B.reset();
        A.cv.set_clip(31, 17, 110, 71);
        B.cv.set_clip(31, 17, 110, 71);
        ref_stroke(A.cv, r, fg, rad, w);
        raster_rrect_stroke(B.cv, r, fg, rad, w);
        A.cv.clear_clip(); B.cv.clear_clip();
        char t2[128];
        std::snprintf(t2, sizeof(t2), "clipped stroke r=(%.2f,%.2f,%.2f,%.2f) rad=%.1f w=%.2f wd=%.0f",
                      r.x, r.y, r.w, r.h, rad, w, float(W));
        compare(t2, A.cv, B.cv, W, H);
        ++cases;
    }
    std::printf("  裁剪用例 %d 组\n", cases);

    std::printf("== raster_poly 等价性 ==\n");
    {
        std::mt19937 rp(777u);
        std::uniform_real_distribution<float> U2(-6.0f, 130.0f);
        std::uniform_int_distribution<int> NZ(3, 14);      // 顶点数
        std::uniform_int_distribution<int> SP(3, 7);       // 星形尖数
        cases = 0;
        for (int i = 0; i < 300; ++i) {
            std::vector<Vec2> pts;
            const int kind = int(rp() % 4);
            if (kind == 0) {                               // 随机凸包近似：极角排序
                const float cx = U2(rp), cy = U2(rp);
                const int m = NZ(rp);
                for (int k = 0; k < m; ++k) {
                    const float ang = 2.0f * 3.14159265f * float(k) / float(m);
                    const float rr = 4.0f + 30.0f * float(rp() % 100) / 100.0f;
                    pts.push_back(Vec2(cx + std::cos(ang) * rr, cy + std::sin(ang) * rr));
                }
            } else if (kind == 1) {                        // 星形（凹）
                pts = star_points(U2(rp), U2(rp), SP(rp), 34.0f, 14.0f);
            } else if (kind == 2) {                        // 面积填充（折线 + 下边界，条形/面积图那种）
                const float x0 = U2(rp), yb = U2(rp) + 40.0f;
                pts.push_back(Vec2(x0, yb));
                for (int k = 0; k < 6; ++k)
                    pts.push_back(Vec2(x0 + float(k) * 14.0f, yb - 5.0f - 25.0f * float(int(rp() % 100)) / 100.0f));
                pts.push_back(Vec2(x0 + 5.0f * 14.0f, yb));
            } else {                                       // 细长条（退化成近似矩形）
                const float x0 = U2(rp), y0 = U2(rp);
                const float w = 2.0f + 20.0f * float(rp() % 100) / 100.0f;
                const float h = 2.0f + 40.0f * float(rp() % 100) / 100.0f;
                pts = { Vec2(x0, y0), Vec2(x0 + w, y0), Vec2(x0 + w, y0 + h), Vec2(x0, y0 + h) };
            }
            const Color& c = (rp() % 4 == 0) ? fg_aa : fg;
            A.reset(); B.reset();
            ref_poly(A.cv, pts, c);
            raster_poly(B.cv, pts, c);
            compare("poly", A.cv, B.cv, W, H);
            ++cases;
        }
        std::printf("  多边形用例 %d 个\n", cases);
    }

    std::printf("== clear / fill_row_fast ==\n");
    {
        Buf C(W, H);
        const Color bg{ 250, 250, 251, 255 };
        C.cv.clear(bg);
        int bad = 0;
        for (int y = 0; y < H; ++y) {
            const uint8_t* p = C.cv.px + size_t(y) * size_t(C.cv.stride);
            for (int x = 0; x < W; ++x) {
                if (p[x * 4 + CH_R] != bg.r || p[x * 4 + CH_G] != bg.g ||
                    p[x * 4 + CH_B] != bg.b || p[x * 4 + CH_A] != 255) ++bad;
            }
        }
        if (bad) { ++g_fail; std::printf("  [FAIL] clear 有 %d 个像素不对\n", bad); }
        else { ++g_pass; std::printf("  clear 整块正确（%dx%d）\n", W, H); }

        // fill_row_fast 越界与裁剪
        Buf D(W, H);
        D.cv.fill_row_fast(10, -50, W + 50, bg);       // 越界应被夹住
        D.cv.fill_row_fast(-5, 0, 10, bg);             // 越界行应无视
        D.cv.fill_row_fast(H + 5, 0, 10, bg);
        D.cv.set_clip(20, 0, 40, H);
        D.cv.fill_row_fast(11, 0, W, bg);              // 应只填 [20,40)
        D.cv.clear_clip();
        int bad2 = 0;
        for (int x = 0; x < W; ++x) {
            const uint8_t* p10 = D.cv.px + size_t(10) * size_t(D.cv.stride) + size_t(x) * 4u;
            if (p10[CH_R] != bg.r) ++bad2;
        }
        for (int x = 0; x < W; ++x) {
            const uint8_t* p11 = D.cv.px + size_t(11) * size_t(D.cv.stride) + size_t(x) * 4u;
            bool want = (x >= 20 && x < 40);
            if ((p11[CH_R] == bg.r) != want) ++bad2;
        }
        if (bad2) { ++g_fail; std::printf("  [FAIL] fill_row_fast 边界/裁剪有 %d 处不对\n", bad2); }
        else { ++g_pass; std::printf("  fill_row_fast 越界夹取 + 裁剪正确\n"); }
    }

    std::printf("\n通过 %d 项，失败 %d 项（全局最大通道差 %d/255）\n", g_pass, g_fail, g_worst);
    return g_fail ? 1 : 0;
}
