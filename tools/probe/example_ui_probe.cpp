// 函数显示器的离线界面夹具。
#define main aino_function_entry
#include "../../examples/function_viewer.cpp"
#undef main

namespace {
int passed = 0, failed = 0;
void expect(bool ok, const char* name) {
    if (ok) ++passed;
    else { ++failed; std::printf("FAIL: %s\n", name); }
}

struct ExampleFrame {
    aino::Ui ui;
    aino::detail::GdiTextRenderer text;
    aino::detail::Canvas canvas;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr, previous = nullptr;
    ExampleFrame() {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = 960;
        info.bmiHeader.biHeight = -640;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* pixels = nullptr;
        bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        dc = CreateCompatibleDC(nullptr);
        previous = HBITMAP(SelectObject(dc, bitmap));
        canvas.px = static_cast<uint8_t*>(pixels);
        canvas.w = 960; canvas.h = 640; canvas.stride = 960 * 4;
        canvas.platform_dc = dc;
        text.init(1, {}, {});
        ui.impl->canvas = &canvas;
        ui.impl->text = &text;
    }
    ~ExampleFrame() {
        text.release();
        SelectObject(dc, previous);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }
    template<class Draw> void frame(Draw draw, aino::Input in = {}) {
        ui.impl->input = in;
        ui.begin_frame(960, 640, 1.f / 60, 1);
        ui.clear(ui.theme().window_bg);
        draw();
        ui.end_frame();
    }
    template<class Draw> void click(Draw draw, float x, float y) {
        aino::Input in;
        in.mouse = {x, y};
        in.down[0] = in.pressed[0] = true;
        frame(draw, in);
        in.down[0] = in.pressed[0] = false;
        in.released[0] = true;
        frame(draw, in);
    }
    template<class Draw> void key(Draw draw, int code, bool ctrl = false) {
        aino::Input in;
        in.key_pressed[code] = true;
        in.key_ctrl[code] = ctrl;
        in.key_down[aino::KEY_CTRL] = ctrl;
        frame(draw, in);
    }
};
}

int main() {
    ExampleFrame f;
    UiState st;
    auto draw = [&] { draw_sidebar(f.ui, st, f.ui.theme()); };
    const Rect list(0, 55, 232, 475);
    for (int cat = 0; cat < kCustomCat; ++cat) {
        st.app.cat = cat;
        st.app.sel = 0;
        st.refresh();
        f.frame(draw);
        expect(f.ui.scroll_offset(list) == 0, "category starts at top");
        aino::Input wheel;
        wheel.mouse = {100, 200};
        wheel.wheel = -1000;
        f.frame(draw, wheel);
        const float offset = f.ui.scroll_offset(list);
        const int last = int(st.presets.size()) - 1;
        const float cy = 65 + 27.f * last - offset + 13;
        f.click(draw, 100, cy);
        expect(st.app.sel == last, "last preset remains reachable at minimum window size");
        const int selected = st.app.sel;
        f.click(draw, 20, 610);
        expect(st.app.sel == selected, "footer cannot activate a clipped list item");
    }
    // 追加预设以覆盖列表溢出和末项点击。
    while (st.presets.size() < 40) {
        Preset copy = st.presets.front();
        copy.name += std::to_string(st.presets.size());
        st.presets.push_back(copy);
    }
    f.frame(draw);
    aino::Input wheel;
    wheel.mouse = {100, 200};
    wheel.wheel = -1000;
    f.frame(draw, wheel);
    const float offset = f.ui.scroll_offset(list);
    expect(offset > 0, "long preset list scrolls");
    f.click(draw, 100, 65 + 27.f * 39 - offset + 13);
    expect(st.app.sel == 39, "last item in long list is reachable");
    const bool dark = st.app.dark;
    f.click(draw, 188, 567);
    expect(st.app.dark != dark, "theme toggle stays outside list clipping");
    st.app.cat = kCustomCat;
    f.frame(draw);
    expect(f.ui.scroll_offset(list) == 0, "custom hints reset scroll position");

    UiState plot;
    plot.refresh();
    plot.reset_params();
    expect(!plot.app.anim, "viewer starts paused");
    Rect card(254, 96, 684, 300);
    auto draw_plot_only = [&] { draw_plot(f.ui, plot, card, f.ui.theme()); };
    static int evaluations = 0;
    plot.presets[0].curve = [](float x, const float* p, float t) {
        ++evaluations;
        return std::sin(x * p[0] + t);
    };
    f.frame(draw_plot_only);
    expect(evaluations > 64, "first plot samples curve");
    int before = evaluations;
    aino::Input hover;
    hover.mouse = {500, 200};
    f.frame(draw_plot_only, hover);
    expect(evaluations - before <= 1, "crosshair reuses curve samples");
    before = evaluations;
    f.ui.set_theme(aino::Theme::dark());
    f.frame(draw_plot_only);
    expect(evaluations == before, "theme change reuses samples");
    auto changed = [&](auto change, const char* message) {
        const int count = evaluations;
        change();
        f.frame(draw_plot_only);
        expect(evaluations > count + 64, message);
    };
    changed([&] { plot.app.p[0] += 0.25f; }, "parameter invalidates samples");
    changed([&] { plot.app.zoom *= 0.9f; }, "zoom invalidates samples");
    changed([&] { plot.app.cx += 0.2f; }, "pan invalidates samples");
    changed([&] { plot.app.t += 0.1f; }, "time invalidates samples");
    changed([&] { card.w -= 20; }, "plot size invalidates samples");
    changed([&] { plot.app.deriv = true; }, "derivative toggle invalidates samples");
    expect(!plot.plot_cache.samples.derivative.empty(), "derivative samples are populated");

    plot.app.cat = kCustomCat;
    plot.refresh();
    for (int mode = 0; mode < 5; ++mode) {
        plot.app.custom_mode = mode;
        plot.app.custom_src = "sin(";
        f.frame(draw_plot_only, hover);
        expect(!plot.app.prog.ok && !plot.plot_cache.valid,
               "invalid custom formula is safe with crosshair");
    }
    plot.app.custom_mode = 1;
    plot.app.custom_src = "cos(u)";
    plot.app.custom_src2 = "sin(";
    f.frame(draw_plot_only, hover);
    expect(plot.app.prog.ok && !plot.app.prog2.ok && !plot.plot_cache.valid,
           "invalid second parameter formula is safe");
    plot.app.custom_mode = 0;
    plot.app.custom_src = "sin(x)";
    f.frame(draw_plot_only);
    const auto samples = plot.plot_cache.samples.points;
    plot.app.custom_src = "cos(x)";
    f.frame(draw_plot_only);
    const auto& updated = plot.plot_cache.samples.points;
    expect(!updated.empty() && samples.front().y != updated.front().y,
           "custom source invalidates samples");

    const auto valid_points = plot.plot_cache.samples.points;
    plot.app.custom_src = "sin(";
    f.frame(draw_plot_only);
    expect(!plot.app.prog.ok && plot.plot_cache.valid, "invalid draft retains previous valid plot");
    expect(plot.plot_cache.samples.points.size() == valid_points.size() &&
               plot.plot_cache.samples.points.front().y == valid_points.front().y,
           "invalid draft retains geometry");
    plot.app.custom_src = "cos(x)";
    f.frame(draw_plot_only);
    plot.save_reference = true;
    f.frame(draw_plot_only);
    expect(plot.references.size() == 1 && !plot.references[0].points.empty(),
           "reference stores world-space snapshot");
    const auto reference_point = plot.references[0].points.front();
    plot.app.p[0] += .5f;
    f.frame(draw_plot_only);
    expect(plot.references[0].points.front().x == reference_point.x &&
               plot.references[0].points.front().y == reference_point.y,
           "parameter edit preserves frozen reference");
    for (int i = 0; i < 4; ++i) {
        plot.save_reference = true;
        f.frame(draw_plot_only);
    }
    expect(plot.references.size() == 3, "reference storage is bounded");

    std::vector<aino::Vec2> discontinuous;
    sample_path(
        -1, 1, 127,
        [](float x) {
            return aino::Vec2(x, 100 / x);
        },
        discontinuous);
    bool bridge = false;
    for (size_t i = 1; i < discontinuous.size(); ++i)
        if (std::isfinite(discontinuous[i - 1].y) && std::isfinite(discontinuous[i].y) &&
            discontinuous[i - 1].x < 0 && discontinuous[i].x > 0)
            bridge = true;
    expect(!bridge, "adaptive sampling splits finite endpoints around a pole");
    Grid undefined;
    undefined.nx = undefined.ny = 1;
    undefined.v = {-1, 1, std::numeric_limits<float>::quiet_NaN(), 1};
    int segments = 0;
    marching(undefined, 0, [&](float, float, float, float) {
        ++segments;
    });
    expect(segments == 0, "undefined cells cannot create false contours");
    expect(field_fraction(3e38f, -3e38f, 3e38f) == 1 && field_fraction(5, 5, 5) == .5f,
           "field normalization handles extremes and constants");
    fx::Program invalid_equation;
    fx::compile("x = sin(", invalid_equation);
    expect(!invalid_equation.ok && invalid_equation.error_offset <= 8,
           "equation errors map into original source");

    UiState paired;
    paired.app.cat = kCustomCat;
    paired.app.custom_mode = 1;
    paired.app.custom_src = "cos(u)";
    paired.app.custom_src2 = "sin(u)";
    auto paired_plot = [&] {
        draw_plot(f.ui, paired, card, f.ui.theme());
    };
    f.frame(paired_plot);
    const auto pair_formula = paired.plot_cache.formula;
    paired.app.custom_src = "2*cos(u)";
    paired.app.custom_src2 = "sin(";
    f.frame(paired_plot);
    expect(paired.plot_cache.formula == pair_formula && paired.app.valid_prog[1].ok,
           "invalid second coordinate preserves complete valid parameter pair");

    Preset placeholder;
    auto editor = [&] {
        draw_plot_only();
        draw_controls(f.ui, plot, Rect(254, 410, 684, 220), f.ui.theme(), Kind::Curve, placeholder);
    };
    f.click(editor, 420, 440);
    expect(f.ui.focused_id() != nullptr, "formula input receives focus");
    f.key(editor, aino::KEY_SPACE);
    expect(!plot.app.anim, "space in formula does not start playback");
    plot.app.zoom = 2;
    f.key(editor, 'R');
    expect(plot.app.zoom == 2, "R in formula does not reset view");
    f.click(editor, 500, 200);
    f.key(editor, aino::KEY_SPACE);
    expect(plot.app.anim, "space toggles playback after focusing plot");
    f.key(editor, 'R', true);
    expect(plot.app.zoom == 2, "Ctrl+R does not reset view");
    aino::Input quick_ctrl;
    quick_ctrl.key_pressed['R'] = true;
    quick_ctrl.key_ctrl['R'] = true;
    f.frame(editor, quick_ctrl);
    expect(plot.app.zoom == 2, "released Ctrl still protects key combination");
    f.key(editor, 'R');
    expect(plot.app.zoom == 1, "R resets plot view");
    const float center = plot.app.cx;
    f.key(editor, aino::KEY_RIGHT);
    expect(plot.app.cx > center, "plot focus accepts keyboard pan");
    aino::Input zoom_out;
    zoom_out.text_input = "-";
    f.frame(editor, zoom_out);
    expect(plot.app.zoom > 1, "plot focus accepts keyboard zoom");
    f.key(editor, aino::KEY_TAB);
    const bool animation = plot.app.anim;
    f.key(editor, aino::KEY_SPACE);
    expect(plot.app.anim == animation, "Tab-focused expression owns Space");
    f.click(editor, 500, 200);
    expect(plot.pinned && !plot.pin_text.empty(), "plot click pins readout");
    const auto pin_text = plot.pin_text;
    f.frame(editor, hover);
    expect(plot.pin_text == pin_text, "hover preserves pinned readout");
    f.key(editor, aino::KEY_ESC);
    expect(!plot.pinned, "Escape clears pinned readout");
    f.click(editor, 300, 602);
    const bool focused_toggle = plot.app.anim;
    f.key(editor, aino::KEY_SPACE);
    expect(plot.app.anim != focused_toggle, "focused playback toggle activates exactly once");

    NumericEdit number;
    float precise = 1;
    auto numeric = [&] {
        numeric_input(f.ui, number, precise, {20, 20, 100, 28}, -3, 3);
    };
    f.frame(numeric);
    f.click(numeric, 60, 34);
    number.draft = "2.5";
    f.key(numeric, aino::KEY_ENTER);
    expect(precise == 2.5f, "numeric edit commits exact value on Enter");
    number.draft = "5";
    f.key(numeric, aino::KEY_ENTER);
    expect(precise == 2.5f && number.invalid, "out-of-range numeric draft preserves valid parameter");
    number.draft = "oops";
    f.key(numeric, aino::KEY_ENTER);
    expect(precise == 2.5f && number.invalid, "invalid numeric draft preserves valid parameter");

    for (int cat = 1; cat < kCustomCat; ++cat) {
        UiState cached;
        cached.app.cat = cat;
        cached.refresh();
        cached.reset_params();
        auto& preset = cached.presets[0];
        if (preset.kind == Kind::Param)
            preset.param = [](float u, const float*, float, float& x, float& y) {
                ++evaluations; x = std::cos(u); y = std::sin(u);
            };
        else if (preset.kind == Kind::Polar)
            preset.curve = [](float x, const float*, float) { ++evaluations; return 1 + std::cos(x); };
        else
            preset.field = [](float x, float y, const float*, float) { ++evaluations; return x * y; };
        auto render = [&] { draw_plot(f.ui, cached, card, f.ui.theme()); };
        before = evaluations;
        f.frame(render);
        expect(evaluations > before + 64, "each plot mode populates samples");
        before = evaluations;
        const auto contour_builds = cached.plot_cache.samples.contour_builds;
        const auto contour_count = cached.plot_cache.samples.contours.size();
        f.frame(render, hover);
        expect(evaluations <= before + 2, "each plot mode reuses samples on hover");
        expect(cached.plot_cache.samples.contour_builds == contour_builds &&
                   cached.plot_cache.samples.contours.size() == contour_count,
               "hover reuses extracted contour segments");
        if (preset.kind == Kind::Param) {
            f.click(render, 500, 200);
            expect(cached.pinned && cached.pin_text.find("u ") != std::string::npos,
                   "parametric point readout includes nearest u");
        }
        before = evaluations;
        cached.app.p[1] += 1;
        f.frame(render);
        expect(evaluations > before + 64, "each plot mode refreshes changed parameters");
        if (preset.kind == Kind::Field) {
            before = evaluations;
            cached.app.contour = true;
            f.frame(render);
            expect(evaluations > before + 64, "contour toggle refreshes grid resolution");
            cached.app.auto_range = false;
            cached.app.range_lo = -2;
            cached.app.range_hi = 4;
            f.frame(render);
            expect(cached.plot_cache.samples.zmin == -2 && cached.plot_cache.samples.zmax == 4,
                   "fixed color limits match cached field range");
        }
    }
    {
        fx::Program program;
        expect(!fx::compile(std::string(20000, '1'), program), "oversized formula rejected");
        expect(!fx::compile(std::string(300, '-') + "x", program), "deep unary expression rejected");
        expect(!fx::compile(std::string(300, '(') + "x" + std::string(300, ')'), program), "deep expression rejected");
        expect(fx::compile("sin(x)+cos(x)", program), "normal expression accepted after rejected input");
    }
    std::printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
