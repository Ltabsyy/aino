// aino 原生组件画廊。目录、搜索、锚点和卡片共用一份清单。
#if defined(_MSC_VER)
#pragma execution_character_set("utf-8")
#endif
#define AINO_IMPLEMENTATION
#include "../aino.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using aino::Color;
using aino::Rect;
using aino::Style;
using aino::SystemIcon;
using aino::Ui;
using aino::Vec2;

namespace {
constexpr float kNavW = 252;
constexpr float kGridGap = 16;
constexpr float kContentMaxW = 820;
constexpr float kNavTop = 80;
constexpr float kNavStep = 36;
constexpr float kFooterH = 112;
constexpr float kFooterBottom = 22;
constexpr float kCardBodyY = 46; // 卡片顶 → 内容：标题带 30 + 内边距 16
constexpr float kCardBottom = 16;
// 日历浮层的内容尺寸（不含 popover 自身 20 的内边距）。
// 探针要用它反推格子坐标，所以做成常量而不是字面量。
constexpr float kDatePanelW = 252, kDatePanelH = 240;
// 间距标尺（8pt 网格）。参照 App Store 的分组节奏：组标题贴着说明走，
// 卡片与下一组之间留最大的那一段，卡片标题与卡片底之间只留一口气。
constexpr float kSectionGap = 40;       // 上一组卡片底 → 下一组标题
constexpr float kHeadingGap = 6;        // 组标题 → 说明
constexpr float kHeaderGap = 24;        // 说明 → 第一张卡片标题
constexpr float kCardTitleGap = 8;      // 卡片标题 → 卡片底
constexpr float kContentBottomPad = 40; // 最后一组卡片 → 内容末尾（滚到底留的余量）
constexpr int kPageCount = 17;
constexpr int kAboutPage = kPageCount - 1; // 关于页固定在末尾
enum CardId {
    ButtonVariants,
    ButtonSizes,
    ButtonLoading,
    InputBasic,
    InputSearch,
    InputMultiline,
    Switches,
    Checkboxes,
    Radios,
    Sliders,
    Steppers,
    Segments,
    Tabs,
    Chips,
    Dropdowns,
    Context,
    Tooltips,
    Date,
    Time,
    Palette,
    Accents,
    Toasts,
    Dialogs,
    Badges,
    Avatars,
    Table,
    BarChart,
    LineChart,
    DonutChart,
    Stat,
    Progress,
    ProgressRings,
    ContentCard,
    Settings,
    Accordions,
    Carousel,
    FrostedPanel,
    Toolbar,
    Breadcrumb,
    Sidebar,
    VirtualList,
    Markdown,
    Empty,
    Typography,
    TypeScale,
    ColorTokens,
    LayoutMetrics,
    About,
    CardCount
};
struct Notification {
    std::string message;
    int kind;
    bool dismissed = false;
};
struct BuildRow {
    const char *name;
    int kib;
    float ms;
    const char *status;
};
const std::array<BuildRow, 5> kBuildRows = {{{"aino_demo", 128, 6.5f, "通过"},
                                             {"gallery", 342, 11.2f, "通过"},
                                             {"fltk_hello", 96, 3.1f, "待审"},
                                             {"bench_raster", 214, 26.3f, "回退"},
                                             {"layout_probe", 77, 1.9f, "通过"}}};
struct MaterialEditor {
    aino::Window *parent = nullptr;
    bool open = false;
    std::string created_name, created_description;
    std::string name, description;
    std::unique_ptr<aino::Window> window;
};
struct BodyMeasurements {
    aino::Theme theme;
    float dpi = 0;
    bool chip_removed = false;
    std::array<bool, 3> expanded{};
    std::array<float, CardCount> widths{}, heights{};
};
struct App {
    aino::Image icon;
    bool dark = std::getenv("AINO_DARK") && std::strcmp(std::getenv("AINO_DARK"), "0") != 0;
    int appearance = dark ? 0 : 1, well = 0, page = 0, pending_anchor = 0, nav_page = -1;
    bool custom_accent = false;
    Color custom_color = Color::hex(0x007AFF);
    bool nav_open = false;
    float nav_w = kNavW, nav_offset = 0, nav_view_height = 0;
    std::string query, previous_query;
    int hits = 0;
    std::string project = "", email = "", search, password = "aino-demo", invalid_email = "hello@";
    std::string note = "以原生体验为先，保留细腻的层次与流畅交互。";
    bool password_visible = false;
    bool analytics = true, cloud = false, compact = true, remember = true, follow_tint = true;
    bool readonly = false, privacy = true, running = true;
    int radio = 0, seg = 1, chart_view = 0, tab = 0;
    float vol = 44, opacity = 78, step = 12, second_step = 3, loading_left = 0, progress_phase = 0;
    float glass_blur = 16, glass_opacity = .38f, glass_corner = 24;
    float glass_x = .5f, glass_y = .5f, glass_grab_x = 0, glass_grab_y = 0;
    bool glass_dragging = false;
    aino::GlassPanel glass_panel{0};
    bool chips[4] = {true, false, false, true}, chip_removed = false;
    bool date_open = false, color_open = false, dlg = false, confirm = false;
    int cy = 2026, cm = 11, cd = 10, hour = 9, minute = 30, menu_pick = -1, ctx_pick = -1;
    int sort_column = -1;
    bool sort_desc = false;
    bool expanded[3] = {true, false, false};
    int pending_accordion = -1;
    int slide = 0, page_no = 3, filter = 0, side_sel = 0, virtual_selected = -1;
    std::vector<Notification> notices;
    bool open_material = false;
    std::string material_name, material_description;
    std::shared_ptr<MaterialEditor> material_editor = std::make_shared<MaterialEditor>();
    std::array<Rect, CardCount> card_rects{};
    std::array<float, kPageCount> section_y{};
    Rect content_view;
    float content_height = 0, content_offset = 0;
    int visible_cards = 0, virtual_drawn = 0;
    BodyMeasurements body_measurements;
};
struct Card {
    CardId id;
    const char *name;
    const char *tag;
    const char *keywords;
    bool wide = false;
};
struct Page {
    SystemIcon icon;
    const char *group;
    const char *name;
    const char *anchor;
    const char *desc;
    int first;
    int count;
    float min_column = 300;
    bool full = false;
};
const Card kCards[] = {
    {ButtonVariants, "语义层级", "7 styles", "button 按钮 继续 次要 标准 描边 ghost 删除 禁用"},
    {ButtonSizes, "尺寸与图标", "size", "button icon 图标 复制 收藏 更多 small regular large"},
    {ButtonLoading, "胶囊与加载态", "pill", "button loading spinner 胶囊 加载"},
    {InputBasic, "基础输入", "focus ring", "input 项目 邮箱 输入"},
    {InputSearch, "搜索与密码", "affix", "search password 搜索 密码 错误"},
    {InputMultiline, "多行输入", "textarea", "textarea markdown 多行 字符"},
    {Switches, "开关", "Switch", "switch toggle 开关 同步"},
    {Checkboxes, "复选框", "Checkbox", "checkbox 记住 强调色 只读"},
    {Radios, "单选组", "Radio", "radio 单选 分辨率 hevc"},
    {Sliders, "滑块", "range", "slider range 音量 透明度"},
    {Steppers, "步进器", "Stepper", "stepper 数量 增减"},
    {Segments, "分段控件", "spring thumb", "segmented 日 周 月 图表 表格"},
    {Tabs, "标签页", "tabs", "tabs 概览 性能 日志"},
    {Chips, "标签", "Chip", "chip 标签 badge 状态"},
    {Dropdowns, "下拉选择", "popover", "select menu 下拉 项目 外观"},
    {Context, "右键菜单", "context", "context 右键 重命名"},
    {Tooltips, "悬浮提示", "tooltip", "tooltip 上传 下载 编辑 删除"},
    {Date, "日期选择", "calendar", "date calendar 日期 日历"},
    {Time, "时间选择", "scroll wheel", "time 时间 小时 分钟 滚轮"},
    {Palette, "调色板", "RGB", "color palette rgb rgba 颜色 调色板 主题"},
    {Accents, "系统强调色", "8 swatches", "color accent 强调色 主题"},
    {Toasts, "通知", "toast", "toast 成功 信息 错误 通知"},
    {Dialogs, "对话框", "modal", "dialog modal 标准 危险 删除"},
    {Badges, "徽章与键帽", "Badge / kbd", "badge kbd beta 在线 待同步 冲突"},
    {Avatars, "头像与骨架屏", "loading", "avatar skeleton 头像 骨架"},
    {Table, "构建产物", "sortable", "table 表格 排序 构建"},
    {BarChart, "柱状图", "bar", "chart bars 柱状 帧耗时"},
    {LineChart, "折线图", "area + line", "chart line 内存 曲线"},
    {DonutChart, "环形图", "donut", "chart donut 缓存 渲染 纹理 布局"},
    {Stat, "指标卡", "stat", "stat 指标 渲染 性能"},
    {Progress, "进度条", "determinate", "progress 下载 进度 不确定"},
    {ProgressRings, "环形进度", "ring", "progress ring 环形 75 30"},
    {ContentCard, "内容卡片", "content", "card engine 内容 详情 启动"},
    {Settings, "设置行", "row", "settings 通用 网络 隐私"},
    {Accordions, "折叠面板", "details", "accordion 折叠 面板"},
    {Carousel, "轮播", "scroll-snap", "carousel release design engine 轮播", true},
    {FrostedPanel, "磨砂面板", "glass", "glass frosted blur 磨砂 玻璃 面板 模糊 材质"},
    {Toolbar, "工具栏", "toolbar", "toolbar 翻页 筛选"},
    {Breadcrumb, "面包屑", "path", "breadcrumb 资料库 设计系统"},
    {Sidebar, "侧边栏条目", "nav", "sidebar nav 工作台 素材 成员"},
    {VirtualList, "虚拟列表", "10 000 rows", "virtual list 一万 列表"},
    {Markdown, "Markdown 排版示例", "md", "markdown 标题 粗体 列表 代码"},
    {Empty, "空状态", "empty", "empty 无素材 新建"},
    {Typography, "分隔与排版", "layout", "typography divider 分隔 排版"},
    {TypeScale, "字号阶梯", "type scale", "typography 字号 字重 大小 标题 正文", true},
    {ColorTokens, "颜色令牌", "tokens", "color token 颜色 令牌 语义 色板 hex", true},
    {LayoutMetrics, "平台度量", "macOS / iOS", "layout metrics 间距 边距 行高 圆角 触摸目标 度量", true},
    {About, "关于", "about", "about 关于 版本 作者 license 许可证 github 致谢", true},
};
const Page kPages[] = {
    {SystemIcon::Pointer, "基础", "按钮", "buttons", "Button · 按钮样式 / 3 种尺寸 / 图标 / 加载态", 0, 3},
    {SystemIcon::Text, "基础", "输入框", "inputs", "Text Field · 搜索 / 密码 / 多行", 3, 3},
    {SystemIcon::Toggle, "基础", "开关与选择", "selection", "Selection · 开关 / 复选 / 单选", 6, 3},
    {SystemIcon::Slider, "基础", "滑块与步进", "sliders", "Value · 连续与离散数值", 9, 2},
    {SystemIcon::Segment, "基础", "分段与标签", "segmented", "Segmented · Tabs · Chip", 11, 3},
    {SystemIcon::Menu, "浮层", "菜单", "menus", "Menu · 下拉 / 右键 / 悬浮提示", 14, 3},
    {SystemIcon::Calendar, "浮层", "日期与时间", "datetime", "Date & Time · 原生日历与滚轮", 17, 2},
    {SystemIcon::Palette, "浮层", "颜色", "color", "Color · 全局强调色联动", 19, 2},
    {SystemIcon::Bell, "浮层", "反馈", "feedback", "Feedback · 通知 / 对话框 / 状态", 21, 4},
    {SystemIcon::Table, "数据", "表格", "table", "Table · 点击表头排序", 25, 1, 300, true},
    {SystemIcon::Chart, "数据", "图表", "charts", "Charts · 柱状 / 折线 / 环形 / 指标", 26, 4, 380},
    {SystemIcon::Loader, "数据", "进度", "progress", "Progress · 线性与环形", 30, 2},
    {SystemIcon::Card, "容器", "卡片与列表", "cards", "Containers · 内容 / 设置 / 磨砂材质", 32, 5},
    {SystemIcon::Navigation, "容器", "导航", "navigation", "Navigation · 工具栏与路径", 37, 3},
    {SystemIcon::List, "容器", "高级列表", "advanced", "Advanced · 大数据 / Markdown / 空状态", 40, 4},
    {SystemIcon::Text, "规范", "风格", "style", "Style · 字号阶梯 / 颜色令牌 / macOS 与 iOS 布局度量", 44, 3,
     380},
    {SystemIcon::Info, "关于", "关于", "about", "About · 版本、许可证与第三方组件", 47, 1, 380, true},
};
static_assert(sizeof(kCards) / sizeof(kCards[0]) == CardCount, "card manifest mismatch");
static_assert(sizeof(kPages) / sizeof(kPages[0]) == kPageCount, "section manifest mismatch");

std::string lower_ascii(std::string value) {
    for (char &c : value)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return value;
}
const char *kAccentNames[] = {"Blue", "Indigo", "Purple", "Pink", "Red", "Orange", "Green", "Teal"};
Color accent_color(int index, bool dark = false) {
    const auto th = dark ? aino::Theme::dark() : aino::Theme::light();
    const Color colors[] = {th.blue, th.indigo, th.purple, th.pink, th.red, th.orange, th.green, th.teal};
    return colors[std::max(0, std::min(7, index))];
}
Color current_accent(const App &a) {
    return a.custom_accent ? a.custom_color : accent_color(a.well, a.dark);
}
Color sidebar_icon_tint(const App &a) {
    if (a.custom_accent || a.well != 0)
        return current_accent(a);
    return a.dark ? Color::hex(0x28B7FF) : Color::hex(0x0084F7);
}
std::string color_hex(Color color) {
    char text[8];
    std::snprintf(text, sizeof(text), "#%02X%02X%02X", color.r, color.g, color.b);
    return text;
}
aino::Theme gallery_theme(const App &a) {
    auto th = a.dark ? aino::Theme::dark() : aino::Theme::light();
    // 示例保留固定的次级灰阶，避免卡片和窗口底色改变文字层次。
    th.label2 = a.dark ? aino::Color(0xA0, 0xA0, 0xA6, 255) : aino::Color(0x6E, 0x6E, 0x73, 255);
    th.label3 = a.dark ? aino::Color(0x6E, 0x6E, 0x73, 255) : aino::Color(0x98, 0x98, 0x9D, 255);
    th.set_tint(current_accent(a));
    return th;
}
bool system_dark() {
#ifdef _WIN32
    // 动态读取避免给单头示例增加 advapi32 链接依赖。
    using ReadValue = LSTATUS(WINAPI *)(HKEY, LPCWSTR, LPCWSTR, DWORD, LPDWORD, PVOID, LPDWORD);
    HMODULE dll = LoadLibraryW(L"advapi32.dll");
    if (!dll)
        return true;
    // 走库里的 dll_proc：它把 FARPROC → 具体签名的转换收敛到一处（-Wextra 下
    // 直接 reinterpret_cast 会报 cast-function-type）。
    auto read = aino::detail::dll_proc<ReadValue>(dll, "RegGetValueW");
    DWORD value = 0, bytes = sizeof(value);
    LSTATUS status = read ? read(HKEY_CURRENT_USER,
                                 L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Perso"
                                 L"nalize",
                                 L"AppsUseLightTheme", 0x00000010, nullptr, &value, &bytes)
                          : ERROR_INVALID_FUNCTION;
    FreeLibrary(dll);
    return status != ERROR_SUCCESS || value == 0;
#elif defined(__APPLE__)
    CFPropertyListRef value =
        CFPreferencesCopyValue(CFSTR("AppleInterfaceStyle"), kCFPreferencesAnyApplication,
                               kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
    const bool dark = value && CFGetTypeID(value) == CFStringGetTypeID() &&
                      CFStringCompare(static_cast<CFStringRef>(value), CFSTR("Dark"), 0) == kCFCompareEqualTo;
    if (value)
        CFRelease(value);
    return dark;
#else
    const char *theme = std::getenv("GTK_THEME");
    return theme && lower_ascii(theme).find("dark") != std::string::npos;
#endif
}
void set_appearance(Ui &ui, App &a, int mode) {
    a.appearance = mode;
    a.dark = mode == 0 || (mode == 2 && system_dark());
    ui.set_theme(gallery_theme(a));
}
void set_accent(Ui &ui, App &a, int index) {
    a.well = std::max(0, std::min(7, index));
    a.custom_accent = false;
    ui.set_theme(gallery_theme(a));
}
// 弹一条通知。ui 参数不再需要（通知只是往 App 里塞数据），保留位置会诱使
// 后续调用者以为它有用 —— 直接省略参数名。
void notify(Ui &, App &a, std::string message, int kind = 0) {
    ++a.hits;
    if (a.notices.size() == 3)
        a.notices.erase(a.notices.begin());
    a.notices.push_back({std::move(message), kind, false});
}
void label(Ui &ui, const std::string &text, Rect r, float size = 13, bool muted = false, int weight = 400) {
    ui.draw_text(text, r, muted ? ui.theme().label2 : ui.theme().label, Style().font(size).weight(weight));
}
void ring(Ui &ui, float cx, float cy, float radius, float fraction, Color color, float thickness = 3,
          float start = -1.57079633f) {
    fraction = std::max(0.f, std::min(1.f, fraction));
    int n = std::max(1, int(120 * fraction));
    for (int i = 0; i < n; ++i) {
        float p = start + 6.2831853f * fraction * i / n, q = start + 6.2831853f * fraction * (i + 1) / n;
        ui.draw_line(cx + radius * std::cos(p), cy + radius * std::sin(p), cx + radius * std::cos(q),
                     cy + radius * std::sin(q), color, thickness);
    }
}
bool icon(Ui &ui, SystemIcon type, const char *hint, Rect r, Style style = Style().secondary()) {
    // 命中、焦点和表面复用按钮，符号由系统绘制。
    const bool clicked = ui.icon_button("", r, style);
    ui.system_icon(type, r.inset(6),
                   style.disabled ? ui.theme().label3 : (!style.fg.is_none() ? style.fg : ui.theme().label));
    if (!ui.measuring())
        ui.tooltip(r, hint);
    return clicked;
}
struct Flow {
    Rect area;
    float x, y, row_h = 0, gap = 10;
    explicit Flow(Rect r) : area(r), x(r.x), y(r.y) {}
    Rect next(float w, float h = 24) {
        w = std::min(w, area.w);
        if (x > area.x && x + w > area.right() + .1f) {
            x = area.x;
            y += row_h + gap;
            row_h = 0;
        }
        Rect r{x, y, w, h};
        x += w + gap;
        row_h = std::max(row_h, h);
        return r;
    }
    float bottom() const {
        return y + row_h;
    }
    void line() {
        x = area.x;
        y += row_h + gap;
        row_h = 0;
    }
};
void well(Ui &ui, Rect r) {
    ui.panel(r, Style().muted_text());
}
void swatches(Ui &ui, App &a, Rect area, float size = 24, float gap = 10) {
    Flow flow(area);
    flow.gap = gap;
    for (int i = 0; i < 8; ++i) {
        Rect r = flow.next(size, size);
        Color c = accent_color(i);
        if (ui.color_well(c, r, Style().corner(size / 2)))
            set_accent(ui, a, i);
        if (!a.custom_accent && a.well == i)
            ui.stroke_rect(r.outset(3), c, size / 2 + 3, 1.5f);
        ui.tooltip(r, kAccentNames[i]);
    }
}
void draw_buttons(Ui &ui, App &a, CardId id, Rect b) {
    Flow flow(b);
    if (id == ButtonVariants) {
        const char *names[] = {"继续", "次要", "标准", "描边", "轻量", "删除", "禁用"};
        for (int i = 0; i < 7; ++i) {
            Style st = Style().font(13).secondary();
            if (i == 0)
                st.primary();
            else if (i == 2)
                st.standard();

            if (i == 3)
                st.outline();
            if (i == 4)
                st.ghost();
            if (i == 5)
                st.destructive();
            if (i == 6)
                st.off();
            if (ui.button(names[i], flow.next(ui.text_width(names[i], 13) + 30), st))
                notify(ui, a, std::string("已点击 ") + names[i]);
        }
    } else if (id == ButtonSizes) {
        const char *names[] = {"Small", "Regular", "Large"};
        const float h[] = {20, 24, 28};
        for (int i = 0; i < 3; ++i)
            if (ui.button(names[i], flow.next(i == 0 ? 65.f : 78.f, h[i]), Style().secondary()))
                notify(ui, a, names[i]);
        flow.line();
        const char *hints[] = {"复制", "收藏", "更多"};
        const SystemIcon types[] = {SystemIcon::Copy, SystemIcon::Star, SystemIcon::More};
        for (int i = 0; i < 3; ++i)
            if (icon(ui, types[i], hints[i], flow.next(24, 24)))
                notify(ui, a, hints[i]);
    } else {
        for (const char *name : {"立即生成", "订阅更新"})
            if (ui.button(name, flow.next(104), Style().primary().corner(16)))
                notify(ui, a, std::string(name) + "已提交");
        flow.line();
        Rect r = flow.next(126);
        Style loading = Style().secondary().corner(16);
        if (a.loading_left > 0)
            loading.off();
        if (ui.button(a.loading_left > 0 ? "       加载中…" : "点我加载", r, loading)) {
            a.loading_left = 1.6f;
        }
        const bool loading_hover = ui.hovered(r);
        if (a.loading_left > 0) {
            ui.spinner({r.x + 12, r.y + 4, 16, 16}, Style().color(ui.theme().label).animate(loading_hover));
            if (loading_hover) {
                a.loading_left = std::max(0.f, a.loading_left - ui.frame_dt());
                if (a.loading_left == 0)
                    notify(ui, a, "加载完成");
                ui.request_animation_frame();
            }
        }
    }
}
void draw_frosted_panel(Ui &ui, App &a, Rect b) {
    const Rect preview{b.x, b.y, b.w, 148};
    ui.fill_rect_grad(preview, Color::hex(0xE98D9E), Color::hex(0x344D9A));
    ui.push_clip(preview);
    ui.fill_circle(preview.x + preview.w * .18f, preview.y + 35, 44, Color::hex(0xFFB454));
    ui.fill_circle(preview.right() - 38, preview.y + 48, 52, Color::hex(0x43C6C8));
    ui.fill_circle(preview.x + preview.w * .7f, preview.bottom() - 10, 48, Color::hex(0xD85FB7));
    const float panel_w = std::min(220.f, preview.w - 48);
    const float panel_h = 78;
    const float travel_x = preview.w - panel_w;
    const float travel_y = preview.h - panel_h;
    Rect panel{preview.x + travel_x * a.glass_x, preview.y + travel_y * a.glass_y, panel_w, panel_h};
    const auto &input = ui.raw_input();
    bool glass_focused = false;
    if (!ui.measuring()) {
        const uint64_t id = ui.impl->widget_id("gallery_glass", preview, 0,
            uint64_t(reinterpret_cast<uintptr_t>(&a.glass_panel)));
        const auto hit = aino::detail::interact(ui.impl, id, panel, true);
        if (hit.pressed) {
            a.glass_dragging = true;
            a.glass_grab_x = input.mouse.x - panel.x;
            a.glass_grab_y = input.mouse.y - panel.y;
        }
        if (!input.down[0])
            a.glass_dragging = false;
        if (a.glass_dragging) {
            a.glass_x = std::max(0.f, std::min(1.f, (input.mouse.x - a.glass_grab_x - preview.x) / travel_x));
            a.glass_y = std::max(0.f, std::min(1.f, (input.mouse.y - a.glass_grab_y - preview.y) / travel_y));
            panel.x = preview.x + travel_x * a.glass_x;
            panel.y = preview.y + travel_y * a.glass_y;
        }
        const Rect visible = ui.impl->clip_logic_on ? panel.intersect(ui.impl->clip_logic_cur) : panel;
        glass_focused = !visible.empty() && aino::detail::is_focused(ui.impl, id)
            && !ui.impl->gate_blocked_here(visible);
        if (glass_focused) {
            const Vec2 movement = aino::detail::keyboard_move(input);
            if (travel_x > 0)
                a.glass_x = std::clamp(a.glass_x + movement.x / travel_x, 0.0f, 1.0f);
            if (travel_y > 0)
                a.glass_y = std::clamp(a.glass_y + movement.y / travel_y, 0.0f, 1.0f);
            panel.x = preview.x + travel_x * a.glass_x;
            panel.y = preview.y + travel_y * a.glass_y;
        }
        if (hit.hovered || a.glass_dragging)
            ui.set_cursor(aino::Cursor::Hand);
    }
    const bool dark = ui.theme().is_dark();
    const Color material = dark ? Color(25, 28, 42, static_cast<uint8_t>(a.glass_opacity * 255))
                                : Color(255, 255, 255, static_cast<uint8_t>(a.glass_opacity * 255));
    const Style glass_style = Style().blur(a.glass_blur).background(material);
    if (ui.measuring() || (panel.y >= 0 && panel.bottom() <= ui.height()))
        panel = a.glass_panel.draw(ui, panel, a.glass_corner, glass_style);
    else
        ui.glass(panel, a.glass_corner, glass_style);
    label(ui, "磨砂面板", {panel.x + 16, panel.y + 12, panel.w - 32, 22}, 13, false, 600);
    label(ui, "拖动面板移动", {panel.x + 16, panel.y + 38, panel.w - 32, 20}, 11);
    if (glass_focused)
        aino::detail::paint_focus_ring(ui, panel, a.glass_corner, ui.theme().focus_ring);
    ui.pop_clip();
    const char *titles[] = {"模糊半径", "材质浓度", "圆角半径"};
    float *values[] = {&a.glass_blur, &a.glass_opacity, &a.glass_corner};
    const float minimum[] = {1, .12f, 8};
    const float maximum[] = {30, .72f, 32};
    for (int i = 0; i < 3; ++i) {
        const float y = preview.bottom() + 16 + i * 48;
        char value[24];
        if (i == 1)
            std::snprintf(value, sizeof(value), "%.0f%%", *values[i] * 100);
        else
            std::snprintf(value, sizeof(value), "%.0f", *values[i]);
        label(ui, titles[i], {b.x, y, b.w - 54, 18}, 12);
        ui.draw_text(value, {b.right() - 50, y, 50, 18}, ui.theme().label2, Style().font(11).right());
        ui.slider(values[i], minimum[i], maximum[i], {b.x, y + 22, b.w, 20});
    }
}
void draw_inputs(Ui &ui, App &a, CardId id, Rect b) {
    const Style field = Style().font(13);
    if (id == InputBasic) {
        label(ui, "项目名称", {b.x, b.y, b.w, 18}, 12, true);
        ui.input(&a.project, {b.x, b.y + 24, b.w, 24}, Style(field).hint("例如：组件预览"));
        label(ui, "工作邮箱", {b.x, b.y + 68, b.w, 18}, 12, true);
        ui.input(&a.email, {b.x, b.y + 92, b.w, 24}, Style(field).hint("name@company.com"));
        label(ui, "用于接收项目协作通知", {b.x, b.y + 128, b.w, 18}, 11, true);
    } else if (id == InputSearch) {
        ui.search_field(&a.search, {b.x, b.y, b.w, 24}, Style(field).hint("搜索文件、命令…"));
        ui.input(&a.password, {b.x, b.y + 44, b.w - 32, 24}, Style(field).secret(!a.password_visible));
        if (icon(ui, SystemIcon::Eye, a.password_visible ? "隐藏密码" : "显示密码",
                 {b.right() - 24, b.y + 44, 24, 24}, Style().ghost()))
            a.password_visible = !a.password_visible;
        ui.input(&a.invalid_email, {b.x, b.y + 88, b.w, 24}, Style(field).stroke(1, ui.theme().red));
        label(ui, "请输入有效的电子邮箱地址", {b.x, b.y + 124, b.w, 18}, 11, true);
    } else {
        label(ui, "内容", {b.x, b.y, b.w, 18}, 12, true);
        ui.textarea(&a.note, {b.x, b.y + 24, b.w, 104}, Style(field).wrap_text());
        if (aino::utf8_count(a.note) > 500) {
            auto cp = aino::utf8_codepoints(a.note);
            a.note = aino::utf8_from_codepoints(cp, 0, 500);
        }
        label(ui, "纯文本输入", {b.x, b.y + 138, b.w - 66, 18}, 11, true);
        ui.draw_text(std::to_string(aino::utf8_count(a.note)) + " / 500", {b.right() - 65, b.y + 138, 65, 18},
                     ui.theme().label3, Style().font(11).right());
    }
}
void draw_selection(Ui &ui, App &a, CardId id, Rect b) {
    // 三张卡统一 44 的行节奏 —— macOS 设置里的单行高度，也是 Apple 的触摸下限。
    // 原来开关 40、复选 40（行高 28）、单选 37 三套节奏，并排的两张卡因此不等高，
    // 单选组还比上一行矮一截。行间补一条发丝线，读起来才是"一组设置"而不是
    // 几个散落的控件。
    const float row_h = 44.f;
    if (id == Switches) {
        bool *values[] = {&a.analytics, &a.cloud, &a.compact};
        const char *labels[] = {"允许分析数据", "iCloud 自动同步", "紧凑尺寸"};
        for (int i = 0; i < 3; ++i) {
            const float y = b.y + row_h * float(i);
            if (i)
                ui.separator({b.x, y - 1, b.w, 1});
            // 行的整高都交给文字盒：这样文字是精确垂直居中的（不用 +9 这类魔数），
            // 卡片高度也正好由 3×44 决定 —— 否则开关卡会比复选框卡矮一截。
            ui.draw_text(labels[i], {b.x, y, b.w - 76, row_h}, ui.theme().label,
                         Style().font(13).left().middle());
            // 第三行是"紧凑尺寸"的样例，仍然用小的那个开关（44×20）。
            const bool compact = i == 2;
            ui.toggle(values[i], Rect::centered(b.right() - 27, y + row_h * .5f, compact ? 44.f : 54.f,
                                                compact ? 20.f : 24.f));
        }
    } else if (id == Checkboxes) {
        for (int i = 0; i < 3; ++i) {
            const float y = b.y + row_h * float(i);
            if (i)
                ui.separator({b.x, y - 1, b.w, 1});
            const Rect row(b.x, y, b.w, row_h);
            if (i == 0)
                ui.checkbox(&a.remember, "记住选项", row);
            else if (i == 1)
                ui.checkbox(&a.follow_tint, "跟随强调色", row);
            else
                ui.checkbox(&a.readonly, "禁用只读", row, Style().off());
        }
    } else {
        ui.radio_group({"原始分辨率", "高效 HEVC", "低带宽"}, &a.radio, {b.x, b.y, b.w, row_h * 3});
        ui.separator({b.x, b.y + row_h - 1, b.w, 1});
        ui.separator({b.x, b.y + row_h * 2 - 1, b.w, 1});
    }
}
void draw_values(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Sliders) {
        float *values[] = {&a.vol, &a.opacity};
        const char *names[] = {"音量", "窗口透明度"};
        for (int i = 0; i < 2; ++i) {
            float y = b.y + i * 64;
            label(ui, names[i], {b.x, y, b.w - 55, 20}, 12, true);
            ui.draw_text(std::to_string(int(*values[i])) + "%", {b.right() - 48, y, 48, 20},
                         ui.theme().label2, Style().font(12).right());
            ui.slider(values[i], 0, 100, {b.x + 4, y + 28, b.w - 8, 24});
        }
    } else {
        label(ui, "数量", {b.x, b.y, b.w, 18}, 12, true);
        ui.stepper(&a.step, 1, 0, 999, {b.x, b.y + 27, std::min(b.w, 154.f), 24});
        label(ui, "每次增减 1", {b.x, b.y + 72, b.w, 18}, 12, true);
        ui.stepper(&a.second_step, 1, 0, 99, {b.x, b.y + 99, std::min(b.w, 154.f), 24});
    }
}
void draw_segments(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Segments) {
        ui.segmented({"日", "周", "月"}, &a.seg, {b.x, b.y, b.w, 24});
        ui.segmented({"图表", "表格"}, &a.chart_view, {b.x, b.y + 48, b.w, 24});
    } else if (id == Tabs) {
        ui.tabs({"概览", "性能", "日志"}, &a.tab, {b.x, b.y, b.w, 34});
        well(ui, {b.x, b.y + 48, b.w, 70});
        const char *text[] = {"概览面板：一切已准备就绪。", "性能面板：示例数据，6.5 ms 平均渲染耗时。",
                              "日志面板：构建成功，0 个错误。"};
        ui.draw_text(text[a.tab], {b.x + 14, b.y + 56, b.w - 28, 54}, ui.theme().label2,
                     Style().font(12).wrap_text());
    } else {
        Flow flow(b);
        const char *names[] = {"设计", "开发", "文档", "预览 ×"};
        for (int i = 0; i < 4; ++i) {
            if (i == 3 && a.chip_removed)
                continue;
            Style st = Style()
                           .corner(12)
                           .font(12)
                           .background(a.chips[i] ? ui.theme().tint.scaled_alpha(.2f) : ui.theme().fill)
                           .color(a.chips[i] ? ui.theme().tint : ui.theme().label2)
                           .secondary();
            if (ui.button(names[i], flow.next(i == 3 ? 72.f : 58.f, 26), st)) {
                if (i == 3)
                    a.chip_removed = true;
                else
                    a.chips[i] = !a.chips[i];
            }
        }
        flow.line();
        const char *states[] = {"Live", "通过", "待审", "失败"};
        Color colors[] = {ui.theme().tint, ui.theme().green, ui.theme().orange, ui.theme().red};
        for (int i = 0; i < 4; ++i)
            ui.badge(states[i], flow.next(52, 22),
                     Style().color(colors[i]).background(colors[i].scaled_alpha(.14f)).font(11).corner(11));
    }
}
void draw_menus(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Dropdowns) {
        if (ui.menu("最近项目", {"最近项目", "名称 A–Z", "创建时间", "清空"}, &a.menu_pick,
                    {b.x, b.y, std::min(170.f, b.w), 24}))
            notify(ui, a, "已切换项目排列：" + std::to_string(a.menu_pick + 1));
        int mode = a.appearance;
        if (ui.select({"深色", "浅色", "跟随系统"}, &mode, {b.x, b.y + 48, std::min(170.f, b.w), 24}))
            set_appearance(ui, a, mode);
    } else if (id == Context) {
        Rect r{b.x, b.y, b.w, 100};
        well(ui, r);
        ui.draw_text("在此区域点击鼠标右键", r, ui.theme().label3, Style().font(12).center());
        if (!ui.measuring() && ui.context_menu(r, {"新建文件", "复制路径", "重命名", "删除"}, &a.ctx_pick))
            notify(ui, a, "菜单操作已执行：" + std::to_string(a.ctx_pick + 1));
    } else {
        Flow flow(b);
        const char *names[] = {"上传", "下载", "编辑", "删除"};
        const SystemIcon types[] = {SystemIcon::Upload, SystemIcon::Download, SystemIcon::Edit,
                                    SystemIcon::Trash};
        for (int i = 0; i < 4; ++i)
            if (icon(ui, types[i], names[i], flow.next(24, 24)))
                notify(ui, a, names[i]);
        label(ui, "悬停查看提示", {b.x, flow.bottom() + 14, b.w, 20}, 11, true);
    }
}
void time_wheel(Ui &ui, int *value, int count, Rect area, const char *name) {
    well(ui, area);
    ui.fill_rect({area.x + 4, area.y + 52, area.w - 8, 26}, ui.theme().fill_hover, 7);
    auto sc = ui.scroll(area, float(area.h));
    if (ui.pointer_available() && area.contains(ui.input().mouse.x, ui.input().mouse.y) &&
        std::fabs(ui.input().wheel) > .01f) {
        int delta = ui.input().wheel > 0 ? -1 : 1;
        *value = (*value + delta + count) % count;
    }
    for (int i = -2; i <= 2; ++i) {
        int v = (*value + i + count) % count;
        char text[8];
        std::snprintf(text, sizeof(text), "%02d", v);
        if (ui.button(text, {area.x + 4, area.y + float(i + 2) * 26, area.w - 8, 26},
                      Style()
                          .ghost()
                          .font(i == 0 ? 20.f : 15.f)
                          .color(i == 0 ? ui.theme().label : ui.theme().label3))) {
            *value = v;
        }
    }
    ui.tooltip(area, name);
}
void draw_datetime(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Date) {
        char text[32];
        std::snprintf(text, sizeof(text), "%04d-%02d-%02d", a.cy, a.cm, a.cd);
        ui.popover(
            text, &a.date_open, {b.x, b.y, std::min(190.f, b.w), 24}, {kDatePanelW, kDatePanelH},
            [&ui, &a](const Rect &r) {
                int y = a.cy, m = a.cm;
                if (ui.calendar(&a.cy, &a.cm, &a.cd, r) && a.cy == y && a.cm == m) {
                    a.date_open = false;
                }
            },
            Style().secondary());
        label(ui, "点击日期打开日历", {b.x, b.y + 48, b.w, 20}, 11, true);
    } else {
        float w = std::min(80.f, (b.w - 24) / 2);
        time_wheel(ui, &a.hour, 24, {b.x, b.y, w, 130}, "滚轮选择小时");
        ui.draw_text(":", {b.x + w, b.y + 52, 24, 26}, ui.theme().label, Style().font(20).center());
        time_wheel(ui, &a.minute, 60, {b.x + w + 24, b.y, w, 130}, "滚轮选择分钟");
        char text[40];
        std::snprintf(text, sizeof(text), "所选时间：%02d:%02d", a.hour, a.minute);
        label(ui, text, {b.x, b.y + 143, b.w, 20}, 12, true);
    }
}
void draw_colors(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Palette) {
        a.custom_color = current_accent(a);
        ui.color_picker(&a.custom_color, &a.color_open, {b.x, b.y, std::min(184.f, b.w), 24},
                        [&ui, &a](Color color) {
                            a.custom_accent = true;
                            for (int i = 0; i < 8; ++i)
                                if (color.rgb24() == accent_color(i, a.dark).rgb24())
                                    set_accent(ui, a, i);
                            ui.set_theme(gallery_theme(a));
                        });
        label(ui, "拖动 RGB 滑杆，实时调整全局强调色", {b.x, b.y + 48, b.w, 24}, 11, true);
    } else {
        swatches(ui, a, {b.x + 4, b.y + 4, b.w - 8, 80});
        Flow flow({b.x + 4, b.y + 4, b.w - 8, 80});
        for (int i = 0; i < 8; ++i)
            flow.next(24, 24);
        const std::string name =
            a.custom_accent ? "自定义 " + color_hex(a.custom_color) : kAccentNames[a.well];
        label(ui, "当前：" + name, {b.x, flow.bottom() + 16, b.w, 20}, 12, true);
    }
}
void draw_feedback(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Toasts) {
        Flow flow(b);
        const char *names[] = {"成功通知", "信息通知", "错误通知"};
        for (int i = 0; i < 3; ++i)
            if (ui.button(names[i], flow.next(90), Style().secondary()))
                notify(ui, a,
                       i == 0   ? "操作已成功完成"
                       : i == 1 ? "有一条新的项目通知"
                                : "操作失败，请重试",
                       i);
        label(ui, "通知固定显示，点击关闭按钮移除", {b.x, flow.bottom() + 14, b.w, 32}, 11, true);
    } else if (id == Dialogs) {
        Flow flow(b);
        if (ui.button("标准对话框", flow.next(110), Style().secondary()))
            a.dlg = true;
        if (ui.button("危险操作", flow.next(96), Style().secondary().color(ui.theme().red)))
            a.confirm = true;
        label(ui, "支持 Escape、取消与确认", {b.x, flow.bottom() + 14, b.w, 26}, 11, true);
    } else if (id == Badges) {
        Flow flow(b);
        const char *names[] = {"Beta", "在线", "待同步", "冲突", "v" AINO_VERSION};
        Color colors[] = {ui.theme().tint, ui.theme().green, ui.theme().orange, ui.theme().red,
                          ui.theme().label2};
        for (int i = 0; i < 5; ++i)
            ui.badge(names[i], flow.next(i == 2 ? 64.f : 52.f, 22),
                     Style().color(colors[i]).background(colors[i].scaled_alpha(.14f)).font(11).corner(11));
        flow.line();
        ui.kbd("⌘", flow.next(28, 26));
        ui.kbd("⇧", flow.next(28, 26));
        ui.kbd("P", flow.next(28, 26));
    } else {
        Flow flow(b);
        const char *names[] = {"YL", "MK", "JS", "+9", "DS"};
        for (int i = 0; i < 5; ++i) {
            Rect r = flow.next(34, 34);
            Color c = accent_color(i + 1);
            ui.fill_circle(r.cx(), r.cy(), 17, c.scaled_alpha(.25f));
            ui.draw_text(names[i], r, c, Style().font(11).semi_bold().center());
        }
        flow.line();
        well(ui, {b.x, flow.y, b.w, 66});
        ui.skeleton({b.x + 12, flow.y + 14, 36, 36}, Style().corner(18));
        ui.skeleton({b.x + 60, flow.y + 15, std::max(24.f, b.w - 80), 10});
        ui.skeleton({b.x + 60, flow.y + 35, std::max(20.f, b.w - 112), 8});
    }
}
std::array<int, 5> sorted_build_rows(int column, bool descending) {
    std::array<int, 5> rows = {0, 1, 2, 3, 4};
    if (column < 0)
        return rows;
    std::stable_sort(rows.begin(), rows.end(), [=](int l, int r) {
        const auto &a = kBuildRows[l];
        const auto &b = kBuildRows[r];
        int cmp = 0;
        if (column == 0)
            cmp = std::strcmp(a.name, b.name);
        else if (column == 1)
            cmp = (a.kib > b.kib) - (a.kib < b.kib);
        else if (column == 2)
            cmp = (a.ms > b.ms) - (a.ms < b.ms);
        else
            cmp = std::strcmp(a.status, b.status);
        return descending ? cmp > 0 : cmp < 0;
    });
    return rows;
}
void draw_table(Ui &ui, App &a, Rect b) {
    const float widths[] = {.40f, .20f, .20f, .20f};
    const char *heads[] = {"目标", "体积", "耗时", "状态"};
    float x = b.x;
    for (int i = 0; i < 4; ++i) {
        float w = b.w * widths[i];
        std::string title = heads[i];
        if (a.sort_column == i)
            title += a.sort_desc ? " ↓" : " ↑";
        if (ui.button(title, {x, b.y, w, 30},
                      Style().ghost().left().font(12).padded(8, 0).color(ui.theme().label3))) {
            a.sort_desc = a.sort_column == i ? !a.sort_desc : false;
            a.sort_column = i;
        }
        x += w;
    }
    auto order = sorted_build_rows(a.sort_column, a.sort_desc);
    for (int row = 0; row < 5; ++row) {
        const auto &item = kBuildRows[order[row]];
        float y = b.y + 32 + row * 37.f;
        if (row % 2 == 0)
            ui.fill_rect({b.x, y, b.w, 36}, ui.theme().fill.scaled_alpha(.5f), 6);
        char kib[24], ms[24];
        std::snprintf(kib, sizeof(kib), "%d KiB", item.kib);
        std::snprintf(ms, sizeof(ms), "%.1f ms", item.ms);
        const std::string cells[] = {item.name, kib, ms, item.status};
        x = b.x;
        for (int col = 0; col < 4; ++col) {
            float w = b.w * widths[col];
            if (col == 3) {
                Color c = item.status == std::string("通过") ? ui.theme().green : ui.theme().orange;
                ui.badge(cells[col], {x + 4, y + 8, std::min(50.f, w - 8), 21},
                         Style().font(11).color(c).background(c.scaled_alpha(.14f)).corner(10));
            } else
                label(ui, cells[col], {x + 8, y, w - 12, 36}, col == 0 ? 12.f : 11.f);
            x += w;
        }
    }
    ui.separator({b.x, b.y + 30, b.w, 1});
}
void draw_charts(Ui &ui, App &, CardId id, Rect b) {
    Color c = ui.theme().tint, muted = ui.theme().label3;
    if (id == BarChart) {
        const float values[] = {8.2f, 6.5f, 9.4f, 5.8f, 7.1f, 6.4f, 4.9f};
        float plotw = b.w - 30, ploth = 128;
        for (int i = 0; i <= 3; ++i) {
            float y = b.y + ploth - i * ploth / 3;
            label(ui, std::to_string(i * 4), {b.x, y - 7, 23, 14}, 10, true);
            ui.draw_line(b.x + 28, y, b.right(), y, ui.theme().separator, .6f);
        }
        for (int i = 0; i < 7; ++i) {
            float w = plotw / 7, x = b.x + 30 + w * i, h = ploth * values[i] / 12;
            ui.fill_rect_grad({x + 4, b.y + ploth - h, w - 10, h}, c, c.darken(.2f), 4);
            label(ui, std::to_string(i + 1), {x, b.y + ploth + 7, w, 18}, 10, true);
        }
        label(ui, "近 7 天 · 帧耗时（ms）", {b.x, b.y + 160, b.w, 18}, 11, true);
    } else if (id == LineChart) {
        const float values[] = {54, 62, 58, 75, 69, 85, 81, 91, 87, 103, 98, 112};
        float h = 128, w = b.w - 36;
        for (int i = 0; i <= 3; ++i) {
            float y = b.y + h - h * i / 3;
            label(ui, std::to_string(40 + i * 30), {b.x, y - 7, 27, 14}, 10, true);
            ui.draw_line(b.x + 32, y, b.right(), y, ui.theme().separator, .6f);
        }
        for (int i = 1; i < 12; ++i) {
            float x0 = b.x + 34 + w * (i - 1) / 11, x1 = b.x + 34 + w * i / 11,
                  y0 = b.y + h - (values[i - 1] - 40) / 90 * h, y1 = b.y + h - (values[i] - 40) / 90 * h;
            for (float x = x0; x < x1; x += 2) {
                float yy = y0 + (y1 - y0) * (x - x0) / (x1 - x0);
                ui.fill_rect_grad({x, yy, 2, b.y + h - yy}, c.scaled_alpha(.24f), c.scaled_alpha(.01f));
            }
            ui.draw_line(x0, y0, x1, y1, c, 2.2f);
        }
        label(ui, "内存占用（MiB） · 最近 12 次采样", {b.x, b.y + 160, b.w, 18}, 11, true);
    } else if (id == DonutChart) {
        const float cx = b.x + 66, cy = b.y + 65;
        const float values[] = {47, 25, 22};
        Color colors[] = {c, ui.theme().purple, ui.theme().teal};
        float start = -1.57079633f;
        for (int i = 0; i < 3; ++i) {
            float fraction = values[i] / 94;
            ring(ui, cx, cy, 48, fraction - .012f, colors[i], 13, start);
            start += fraction * 6.2831853f;
        }
        ui.draw_text("62%", {cx - 36, cy - 19, 72, 30}, ui.theme().label,
                     Style().font(24).semi_bold().center());
        ui.draw_text("已缓存", {cx - 30, cy + 10, 60, 20}, muted, Style().font(11).center());
        const char *labels[] = {"渲染  47", "纹理  25", "布局  22"};
        float lx = b.x + 144;
        for (int i = 0; i < 3; ++i) {
            ui.fill_circle(lx + 4, b.y + 30 + i * 30.f, 3, colors[i]);
            label(ui, labels[i], {lx + 15, b.y + 20 + i * 30.f, b.w - 159, 20}, 11, true);
        }
        label(ui, "分布按 47 : 25 : 22 归一化", {b.x, b.y + 143, b.w, 20}, 11, true);
    } else {
        label(ui, "平均渲染耗时", {b.x, b.y, b.w, 22}, 12, true);
        label(ui, "6.5 ms", {b.x, b.y + 30, b.w, 46}, 36, false, 650);
        ui.draw_text("↓ 75.3% 更快", {b.x, b.y + 92, b.w, 24}, ui.theme().green, Style().font(13).medium());
        label(ui, "相较上一版本 · 示例数据", {b.x, b.y + 130, b.w, 20}, 11, true);
    }
}
void draw_progress(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Progress) {
        label(ui, "下载进度", {b.x, b.y, b.w - 60, 20}, 12, true);
        label(ui, "64%", {b.right() - 40, b.y, 40, 20}, 12);
        ui.progress(.64f, {b.x, b.y + 32, b.w, 6});
        label(ui, "不确定进度 · 悬停预览", {b.x, b.y + 61, b.w, 20}, 12, true);
        Rect track{b.x, b.y + 94, b.w, 6};
        ui.fill_rect(track, ui.theme().track, 3);
        if (!ui.measuring()) {
            ui.push_clip(track);
            if (ui.hovered({b.x, b.y + 61, b.w, 44})) {
                a.progress_phase = std::fmod(a.progress_phase + ui.frame_dt() * .35f, 1.4f);
                ui.request_animation_frame();
            }
            float x = track.x + (a.progress_phase - .2f) * track.w;
            ui.fill_rect({x, track.y, track.w * .4f, 6}, ui.theme().tint, 3);
            ui.pop_clip();
        }
    } else {
        for (int i = 0; i < 2; ++i) {
            float cx = b.x + 45 + i * 106.f, cy = b.y + 46, f = i == 0 ? .75f : .30f;
            ui.progress_ring(f, {cx - 37, cy - 37, 74, 74}, Style().stroke(6, Color::none()));
            ui.draw_text(i == 0 ? "75%" : "30%", {cx - 30, cy - 14, 60, 28}, ui.theme().label,
                         Style().font(16).semi_bold().center());
        }
    }
}
void draw_cards(Ui &ui, App &a, CardId id, Rect b) {
    if (id == ContentCard) {
        Rect r{b.x, b.y, b.w, 170};
        well(ui, r);
        ui.avatar("AI", {r.x + 14, r.y + 14, 36, 36},
                  Style().background(ui.theme().fill).color(ui.theme().label));
        label(ui, "aino 组件示例", {r.x + 62, r.y + 14, r.w - 76, 22}, 13, false, 600);
        label(ui, "C++17 · 立即模式", {r.x + 62, r.y + 39, r.w - 76, 18}, 11, true);
        ui.badge(a.running ? "运行中" : "已停止", {r.x + 14, r.y + 73, 68, 22},
                 Style().color(a.running ? ui.theme().green : ui.theme().label3).secondary().corner(11));
        Flow flow({r.x + 14, r.y + 118, r.w - 28, 34});
        if (ui.button("详情", flow.next(60), Style().secondary()))
            notify(ui, a, "aino 组件示例 · " AINO_VERSION);
        if (ui.button(a.running ? "停止" : "启动", flow.next(60), Style().primary())) {
            a.running = !a.running;
        }
        Rect tail = flow.next(66);
        label(ui, "刚更新", tail, 11, true);
    } else if (id == Settings) {
        const char *titles[] = {"通用", "网络", "隐私"};
        const char *subs[] = {"语言、外观和默认行为", "连接状态与代理", "保护数据与活动记录"};
        for (int i = 0; i < 3; ++i) {
            float y = b.y + i * 64;
            ui.system_icon(i == 0   ? SystemIcon::Settings
                           : i == 1 ? SystemIcon::Network
                                    : SystemIcon::Eye,
                           {b.x, y + 10, 22, 22}, ui.theme().tint);
            label(ui, titles[i], {b.x + 34, y, b.w - 100, 23}, 13);
            label(ui, subs[i], {b.x + 34, y + 25, b.w - 100, 20}, 11, true);
            if (i < 2) {
                if (icon(ui, SystemIcon::Next, i == 0 ? "通用设置" : "网络设置",
                         {b.right() - 28, y + 10, 28, 28}, Style().ghost()))
                    notify(ui, a, std::string(titles[i]) + "设置已打开");
            } else
                ui.toggle(&a.privacy, {b.right() - 54, y + 10, 54, 24});
            if (i < 2)
                ui.separator({b.x, y + 59, b.w, 1});
        }
    } else if (id == Accordions) {
        const char *titles[] = {"如何切换强调色？", "是否依赖第三方库？", "支持哪些平台？"};
        const char *answers[] = {"点击侧边栏底部的色块，或在颜色分类中选择强调色。",
                                 "零第三方依赖，只使用标准 C++17 和系统绘图接口。",
                                 "同一份控件代码支持 Windows、macOS 和 Linux。"};
        float y = b.y;
        for (int i = 0; i < 3; ++i) {
            bool next_open = a.expanded[i];
            if (ui.accordion(titles[i], &next_open, {b.x, y, b.w, 32}))
                a.pending_accordion = i;
            y += 36;
            if (a.expanded[i]) {
                float h = ui.text_height(answers[i], b.w - 24, Style().font(12).wrap_text()) + 12;
                ui.draw_text(answers[i], {b.x + 12, y, b.w - 24, h}, ui.theme().label2,
                             Style().font(12).wrap_text());
                y += h + 6;
            }
            if (i < 2) {
                ui.separator({b.x, y, b.w, 1});
                y += 6;
            }
        }
    } else {
        const char *names[] = {"Release", "Design", "Engine"};
        const char *titles[] = {"为下一次发布做好准备", "让每一次交互都自然", "轻量、原生、零依赖"};
        Rect r{b.x, b.y, b.w, 156};
        ui.panel(r);
        label(ui, names[a.slide], {r.x + 22, r.y + 18, r.w - 44, 22}, 12, true);
        label(ui, titles[a.slide], {r.x + 22, r.y + 50, r.w - 44, 32}, 20, false, 600);
        if (icon(ui, SystemIcon::Prev, "上一张", {r.x + 18, r.bottom() - 42, 28, 28}, Style().ghost()))
            a.slide = (a.slide + 2) % 3;
        if (icon(ui, SystemIcon::Next, "下一张", {r.right() - 46, r.bottom() - 42, 28, 28}, Style().ghost()))
            a.slide = (a.slide + 1) % 3;
        for (int i = 0; i < 3; ++i) {
            Rect dot{r.cx() - 27 + i * 20.f, r.bottom() - 34, 16, 16};
            if (ui.button("slide" + std::to_string(i), dot,
                          Style().ghost().font(.01f).color(Color(0, 0, 0, 1))))
                a.slide = i;
            ui.fill_circle(dot.cx(), dot.cy(), 3.5f, i == a.slide ? ui.theme().tint : ui.theme().label3);
        }
        if (ui.pointer_available() && r.contains(ui.input().mouse.x, ui.input().mouse.y) &&
            ui.input().key_pressed[aino::KEY_RIGHT])
            a.slide = (a.slide + 1) % 3;
    }
}
void draw_navigation(Ui &ui, App &a, CardId id, Rect b) {
    if (id == Toolbar) {
        well(ui, {b.x, b.y, b.w, 46});
        if (icon(ui, SystemIcon::Prev, "上一页", {b.x + 6, b.y + 7, 32, 32},
                 Style().ghost().color(a.page_no == 1 ? ui.theme().label3 : ui.theme().label)))
            a.page_no = std::max(1, a.page_no - 1);
        if (icon(ui, SystemIcon::Next, "下一页", {b.x + 42, b.y + 7, 32, 32}, Style().ghost()))
            a.page_no = std::min(12, a.page_no + 1);
        label(ui, std::to_string(a.page_no) + " / 12", {b.x + 88, b.y + 7, b.w - 100, 32}, 12, true);
        ui.segmented({"全部", "进行中", "已完成"}, &a.filter, {b.x, b.y + 64, b.w, 32});
    } else if (id == Breadcrumb) {
        Flow f(b);
        const char *names[] = {"资料库", "设计系统", "组件预览"};
        for (int i = 0; i < 3; ++i) {
            float w = ui.text_width(names[i], 12) + 4;
            if (ui.button(names[i], f.next(w, 24),
                          Style().ghost().font(12).color(i < 2 ? ui.theme().tint : ui.theme().label)))
                notify(ui, a, std::string("已打开 ") + names[i]);
            if (i < 2)
                ui.system_icon(SystemIcon::Next, f.next(12, 24), ui.theme().label3);
        }
        label(ui, "最后编辑于 2 小时前", {b.x, f.bottom() + 20, b.w, 20}, 11, true);
    } else {
        well(ui, {b.x, b.y, b.w, 128});
        const char *names[] = {"工作台", "素材", "成员"};
        for (int i = 0; i < 3; ++i) {
            Rect r{b.x + 8, b.y + 8 + i * 37.f, b.w - 16, 33};
            if (ui.button(
                    names[i], r,
                    Style()
                        .ghost()
                        .left()
                        .padded(34, 0)
                        .background(a.side_sel == i ? ui.theme().tint.scaled_alpha(.16f) : Color::none())
                        .color(a.side_sel == i ? ui.theme().tint : ui.theme().label2)))
                a.side_sel = i;
            ui.system_icon(i == 0   ? SystemIcon::Card
                           : i == 1 ? SystemIcon::Folder
                                    : SystemIcon::People,
                           {r.x + 8, r.y + 9, 15, 15}, a.side_sel == i ? ui.theme().tint : ui.theme().label3);
            if (i == 0)
                label(ui, "6", {r.right() - 24, r.y, 20, r.h}, 11, true);
        }
    }
}
void draw_advanced(Ui &ui, App &a, CardId id, Rect b) {
    if (id == VirtualList) {
        Rect list{b.x, b.y, b.w, 186};
        well(ui, list);
        a.virtual_drawn = ui.scroll(list.inset(4), 10000, 29.f, [&](int i, const Rect &row) {
            if (ui.button("项目 " + std::to_string(i + 1), row,
                          Style().ghost().left().padded(10, 0).font(12).background(
                              a.virtual_selected == i ? ui.theme().tint.scaled_alpha(.14f) : Color::none())))
                a.virtual_selected = i;
            ui.draw_text("#" + std::to_string(i + 1), {row.right() - 70, row.y, 60, row.h}, ui.theme().label3,
                         Style().font(10).right());
        });
        label(ui, "10,000 行 · 仅绘制可见区域", {b.x, b.y + 198, b.w, 20}, 11, true);
    } else if (id == Markdown) {
        // 固定排版示例，不解析 Markdown 字符串。
        label(ui, "项目说明", {b.x, b.y, b.w, 24}, 19, false, 650);
        label(ui, "本周计划", {b.x, b.y + 42, b.w, 24}, 12, false, 600);
        label(ui, "• 更新组件文档", {b.x, b.y + 78, b.w, 22}, 12);
        label(ui, "• 整理发布记录", {b.x, b.y + 106, b.w, 22}, 12);
        well(ui, {b.x, b.y + 144, b.w, 34});
        ui.draw_mono_text("ui.button(\"Hello\", rect);", b.x + 10, b.y + 154, ui.theme().tint, 11);
    } else if (id == Empty) {
        ui.system_icon(SystemIcon::Folder, {b.cx() - 18, b.y + 2, 36, 36}, ui.theme().label3);
        ui.draw_text(a.material_name.empty() ? "暂无素材" : a.material_name, {b.x, b.y + 53, b.w, 24},
                     ui.theme().label, Style().font(14).semi_bold().center());
        ui.draw_text(a.material_name.empty() ? "创建素材以开始整理项目" : a.material_description,
                     {b.x, b.y + 86, b.w, 24}, ui.theme().label3, Style().font(11).center());
        if (ui.button("新建素材", {b.cx() - 50, b.y + 130, 100, 32}, Style().primary()))
            a.open_material = true;
    } else {
        label(ui, "标题", {b.x, b.y, b.w - 80, 32}, 20, false, 600);
        label(ui, "34 项", {b.right() - 52, b.y, 52, 32}, 12, true);
        ui.separator({b.x, b.y + 46, b.w, 1});
        label(ui, "分组", {b.x, b.y + 64, b.w - 85, 26}, 12, true);
        ui.badge("Default", {b.right() - 70, b.y + 67, 66, 22}, Style().secondary().font(11).corner(11));
        label(ui, "Tabular nums", {b.x, b.y + 112, b.w, 20}, 11, true);
        ui.draw_mono_text("1,234.56", b.x, b.y + 142, ui.theme().label, 22);
    }
}
// ---- 风格规范页 -----------------------------------------------------------
// 展示三件事：字号阶梯、颜色令牌、两个平台的布局度量。
// 度量数字取自官方文档与系统应用：
//   macOS —— 8pt 网格；窗口内容边距 20；标题↔控件 8；分组之间 20；
//            正文 13pt、二级标题 22pt、大标题 26pt；控件高 22（regular）；
//            列表行 28；卡片圆角 8；侧栏 220–260（AppKit 默认 250）。
//   iOS   —— 正文 17pt、大标题 34pt bold；列表行与触摸目标最小 44；
//            页面边距 16；分组卡片圆角 10；分组之间 24；分组标题 13pt 大写字重。
void draw_style(Ui &ui, App &a, CardId id, Rect b) {
    (void)a;
    const auto &th = ui.theme();
    const Color ink = th.label;
    const Color sub = th.label2;

    if (id == TypeScale) {
        struct Row {
            const char *sample;
            float size;
            int weight;
            const char *meta;
        };
        const Row rows[] = {
            {"大标题", 26, 700, "26 / 700 · 页面标题"},
            {"二级标题", 22, 600, "22 / 600 · 分组标题"},
            {"强调正文", 17, 600, "17 / 600 · iOS 正文档"},
            {"正文用 13pt，是 macOS 的默认档", 13, 400, "13 / 400 · macOS 正文"},
            {"说明文字", 12, 400, "12 / 400 · 辅助说明"},
            {"注释与脚注", 11, 400, "11 / 400 · 最小可读档"},
        };
        float y = b.y;
        for (int i = 0; i < 6; ++i) {
            const Row &r = rows[i];
            // 行高跟着字号走：26 号字本身就有 34 的行盒，固定 34 的节奏会让
            // 大标题和二级标题黏在一起。
            const float row_h = std::max(36.f, r.size + 20.f);
            ui.draw_text(r.sample, {b.x, y, b.w - 176, row_h}, ink,
                         Style().font(r.size).weight(r.weight).left());
            ui.draw_text(r.meta, {b.right() - 176, y + row_h - 22, 176, 20}, sub, Style().font(11).right());
            if (i < 5)
                ui.separator({b.x, y + row_h - 1, b.w, 1});
            y += row_h;
        }
        ui.draw_text("macOS 的同名字号比 iOS 小 25–50%：iOS 正文 17pt，macOS 正文 13pt。",
                     {b.x, y + 6, b.w, 20}, sub, Style().font(11).left());
        return;
    }

    if (id == ColorTokens) {
        struct Tok {
            const char *name;
            Color c;
        };
        const Tok toks[] = {
            {"label", th.label}, {"label2", th.label2}, {"label3", th.label3}, {"fill", th.fill},
            {"tint", th.tint},   {"green", th.green},   {"orange", th.orange}, {"red", th.red},
        };
        // 色块是画在卡片上的，hex 也按同一底色合成后再显示 —— 否则
        // label（85% 黑）和 separator（10% 黑）都会印成 #000000，和肉眼看到的方块对不上。
        const Color card_bg = th.window_bg.luminance() < .5f ? th.card_bg : th.control_bg;
        const float cell = b.w / 8.f;
        for (int i = 0; i < 8; ++i) {
            const float x = b.x + cell * float(i);
            const Rect chip(x, b.y, 30, 30);
            ui.fill_rect(chip, toks[i].c, 7);
            // 白色 / 极浅的令牌在白卡片上会看不见，补一圈发丝边。
            if (toks[i].c.a < 250 || toks[i].c.luminance() > .93f)
                ui.stroke_rect(chip, th.separator, 7, 1);
            ui.draw_text(toks[i].name, {x, b.y + 36, cell - 8, 16}, ink, Style().font(11).left());
            ui.draw_text(color_hex(toks[i].c.over(card_bg)), {x, b.y + 52, cell - 8, 14}, sub,
                         Style().font(10).left());
        }
        ui.draw_text("令牌随深浅主题切换；画布里存的是 sRGB，深浅两套都从同一份表里取。",
                     {b.x, b.y + 74, b.w, 18}, sub, Style().font(11).left());
        return;
    }

    // LayoutMetrics
    struct Metric {
        const char *name;
        const char *mac;
        const char *ios;
        const char *note;
    };
    const Metric rows[] = {
        {"内容边距", "20", "16", "窗口或页面的左右留白"},
        {"分组间距", "20", "24", "上一组卡片到下一组标题"},
        {"列表行高", "28", "44", "单行内容 / 触摸最小高度"},
        {"控件高度", "22", "44", "按钮、输入框的常规档"},
        {"卡片圆角", "8", "10", "分组卡片、列表面板"},
        {"正文字号", "13", "17", "SF Pro Text"},
        {"侧栏宽度", "250", "—", "AppKit 默认；iOS 用整个屏幕"},
        {"可点区域", "—", "44", "HIG 要求的最小触摸目标"},
    };
    const float c1 = 0.f, c2 = 0.30f, c3 = 0.52f, c4 = 0.68f;
    ui.draw_text("项目", {b.x + b.w * c1, b.y, b.w * (c2 - c1), 18}, sub, Style().font(11).left());
    ui.draw_text("macOS", {b.x + b.w * c2, b.y, b.w * (c3 - c2), 18}, sub, Style().font(11).left());
    ui.draw_text("iOS", {b.x + b.w * c3, b.y, b.w * (c4 - c3), 18}, sub, Style().font(11).left());
    ui.draw_text("说明", {b.x + b.w * c4, b.y, b.w * (1.f - c4), 18}, sub, Style().font(11).left());
    float y = b.y + 24;
    for (int i = 0; i < 8; ++i) {
        ui.draw_text(rows[i].name, {b.x + b.w * c1, y, b.w * (c2 - c1), 20}, ink, Style().font(12).left());
        ui.draw_text(rows[i].mac, {b.x + b.w * c2, y, b.w * (c3 - c2), 20}, ink,
                     Style().font(12).weight(600).left());
        ui.draw_text(rows[i].ios, {b.x + b.w * c3, y, b.w * (c4 - c3), 20}, ink,
                     Style().font(12).weight(600).left());
        ui.draw_text(rows[i].note, {b.x + b.w * c4, y, b.w * (1.f - c4), 20}, sub, Style().font(11).left());
        if (i < 7)
            ui.separator({b.x, y + 25, b.w, 1});
        y += 26;
    }
    ui.draw_text("粗略换算：1pt = 1 逻辑像素。触屏按 44 走，指针按 22–28 走，是两套度量最大的分界。",
                 {b.x, y + 8, b.w, 18}, sub, Style().font(11).left());
}

// ---- 关于页 ---------------------------------------------------------------
// 版式照 macOS 的「关于本机」：居中图标、名称、版本，下面一条分组信息卡，
// 再下面是两个文字链接和一串许可证说明。整页是**一栏居中**，不走卡片网格 ——
// 所以它没有分组标题带，也没有外层面板（「项目信息」那张卡是内容的一部分）。
void draw_about(Ui &ui, App &a, Rect b) {
    const auto &th = ui.theme();
    const Color sub = th.label2;
    // 内容块宽度固定并居中：About 是单栏版面，窗口再宽也不该把信息卡拉满。
    const float w = std::min(440.f, b.w);
    const float cx = b.x + b.w * 0.5f;
    const float x = cx - w * 0.5f;

    const float icon = 88.f;
    const Rect box = Rect::centered(cx, b.y + icon * 0.5f, icon, icon);
    ui.draw_image(a.icon, box);

    float y = b.y + icon + 18;
    ui.draw_text("Aino", {x, y, w, 36}, th.label, Style().font(26).weight(700).center());
    y += 40;
    ui.draw_text(std::string("版本 ") + AINO_VERSION, {x, y, w, 18}, sub, Style().font(12).center());
    y += 22;
    ui.draw_text("零依赖 · 单头文件 · C++17 原生 UI 库", {x, y, w, 20}, sub, Style().font(13).center());
    y += 34;

    // 信息卡：标题在卡外，卡内按行分隔、分隔线左右各缩进 16（与文字对齐）。
    label(ui, "项目信息", {x + 2, y, w - 4, 20}, 13, true, 600);
    y += 26;
    const float row_h = 46.f;
    const Rect card(x, y, w, row_h * 3);
    ui.panel(card, Style().background(th.window_bg.luminance() < .5f ? th.card_bg : th.control_bg).corner(12));
    struct InfoRow {
        const char *key;
        const char *value;
    };
    const InfoRow rows[] = {
        {"作者", "sudoevolve"}, {"开源协议", "Apache-2.0"}, {"GitHub", "sudoevolve/aino"}};
    for (int i = 0; i < 3; ++i) {
        const float ry = card.y + row_h * float(i);
        ui.draw_text(rows[i].key, {card.x + 16, ry + 13, card.w * .5f, 20}, th.label,
                     Style().font(13).left());
        ui.draw_text(rows[i].value, {card.x + card.w * .5f, ry + 13, card.w * .5f - 16, 20}, sub,
                     Style().font(13).right());
        if (i < 2)
            ui.separator({card.x + 16, ry + row_h, card.w - 32, 1});
    }
    y = card.bottom() + 18;

    // 两个文字链接。Ui 层没有打开浏览器 / 写剪贴板的能力（那是 Window 的事），
    // 所以点了把地址弹成通知 —— 比点了没反应诚实，也不用为一条链接把 Window
    // 传进绘制函数。
    const float link_w = 96.f, link_gap = 24.f;
    const Rect help(cx - link_gap * .5f - link_w, y, link_w, 30);
    if (ui.button("反馈问题", help, Style().ghost()))
        notify(ui, a, "反馈地址：github.com/sudoevolve/aino/issues");
    if (ui.button("第三方许可", {help.right() + link_gap, y, link_w, 30}, Style().ghost()))
        notify(ui, a, "许可证见仓库 LICENSE 与 docs/wiki/README.md", 1);
    y += 30 + 20;

    // 许可证清单：居中、11 号三级灰，和 macOS About 面板底部的致谢同一个调子。
    const char *licenses[] = {"aino · Apache-2.0", "FreeType · FreeType License / GPLv2",
                              "fontconfig · MIT 风格许可"};
    for (const char *line : licenses) {
        ui.draw_text(line, {x, y, w, 18}, sub, Style().font(11).center());
        y += 18;
    }
}

void draw_body(Ui &ui, App &a, CardId id, Rect b) {
    if (id == About) {
        draw_about(ui, a, b);
        return;
    }
    if (id <= ButtonLoading)
        draw_buttons(ui, a, id, b);
    else if (id <= InputMultiline)
        draw_inputs(ui, a, id, b);
    else if (id <= Radios)
        draw_selection(ui, a, id, b);
    else if (id <= Steppers)
        draw_values(ui, a, id, b);
    else if (id <= Chips)
        draw_segments(ui, a, id, b);
    else if (id <= Tooltips)
        draw_menus(ui, a, id, b);
    else if (id <= Time)
        draw_datetime(ui, a, id, b);
    else if (id <= Accents)
        draw_colors(ui, a, id, b);
    else if (id <= Avatars)
        draw_feedback(ui, a, id, b);
    else if (id == Table)
        draw_table(ui, a, b);
    else if (id <= Stat)
        draw_charts(ui, a, id, b);
    else if (id <= ProgressRings)
        draw_progress(ui, a, id, b);
    else if (id == FrostedPanel)
        draw_frosted_panel(ui, a, b);
    else if (id <= Carousel)
        draw_cards(ui, a, id, b);
    else if (id <= Sidebar)
        draw_navigation(ui, a, id, b);
    else if (id >= TypeScale)
        draw_style(ui, a, id, b);
    else
        draw_advanced(ui, a, id, b);
}

struct PlacedCard {
    int index, section;
    Rect rect;
};
struct GalleryLayout {
    std::vector<PlacedCard> cards;
    std::array<float, kPageCount> section_y{};
    std::array<int, kPageCount> counts{};
    float height = 0;
};
struct GalleryFrame {
    bool narrow = false;
    Rect title, caption, search, menu, column, viewport;
};
const char *kGalleryCaption = "48 个原生风格组件 · 零依赖";
GalleryFrame gallery_frame(Ui &ui) {
    GalleryFrame frame;
    frame.narrow = ui.width() <= 900;
    const float rail = frame.narrow ? 0 : kNavW;
    const float available = ui.width() - rail;
    const float inset = available < 500 ? 16.f : 28.f;
    const float width = std::min(kContentMaxW, std::max(1.f, available - 2 * inset));
    const float x = rail + (available - width) * .5f;
    const float menu_width = frame.narrow ? 40.f : 0.f;
    const float title_width = ui.text_width("组件", 26, 700);
    const float search_width = std::min(220.f, std::max(128.f, width * .28f));
    frame.menu = {x - 4, 18, 32, 32};
    frame.title = {x + menu_width, 16, title_width, 40};
    frame.search = {x + width - search_width, 18, search_width, 32};
    const float caption_h = ui.text_height(kGalleryCaption, width, Style().font(13).wrap_text());
    frame.caption = {x, frame.title.bottom() + 4, width, std::max(18.f, caption_h)};
    const float height = frame.caption.bottom() + 16;
    frame.column = {x, height, width, std::max(1.f, ui.height() - height)};
    frame.viewport = {rail, height, available, frame.column.h};
    return frame;
}
float section_heading_height(Ui &ui, const Page &page, float width) {
    return 28 + kHeadingGap +
           std::max(18.f, ui.text_height(page.desc, std::max(1.f, width - 4), Style().font(12).wrap_text())) +
           kHeaderGap;
}
Rect card_body(Rect card) {
    return {card.x + 16, card.y + kCardBodyY, card.w - 32, card.h - kCardBodyY - kCardBottom};
}
bool card_matches(const App &a, int section, int index) {
    std::string q = lower_ascii(a.query);
    if (q.empty())
        return true;
    const auto &p = kPages[section];
    const auto &c = kCards[index];
    return lower_ascii(std::string(p.name) + " " + p.anchor + " " + c.name + " " + c.keywords).find(q) !=
           std::string::npos;
}
float body_height(Ui &ui, App &a, CardId id, float width) {
    auto &cache = a.body_measurements;
    if (cache.heights[id] > 0 && cache.widths[id] == width)
        return cache.heights[id];
    // 绘制函数即测量函数；状态副本防止虚拟列表等测量路径修改真实应用状态。
    App measured = a;
    // 浮层不占常规内容高度；测量时不登记弹层的输入闸门。
    measured.date_open = false;
    measured.color_open = false;
    ui.begin_measure();
    draw_body(ui, measured, id, {0, 0, width, 400});
    Rect used = ui.end_measure();
    cache.widths[id] = width;
    cache.heights[id] = std::max(44.f, used.bottom() + 4);
    return cache.heights[id];
}
GalleryLayout layout_gallery(Ui &ui, App &a, float width, bool narrow) {
    // 普通值编辑不影响卡片高度；仅几何状态变化时重测，避免每帧测量屏幕外内容。
    auto &cache = a.body_measurements;
    const std::array<bool, 3> expanded = {a.expanded[0], a.expanded[1], a.expanded[2]};
    if (cache.dpi != ui.dpi_scale() || !cache.theme.same_as(ui.theme()) ||
        cache.chip_removed != a.chip_removed || cache.expanded != expanded) {
        cache.heights.fill(0);
        cache.theme = ui.theme();
        cache.dpi = ui.dpi_scale();
        cache.chip_removed = a.chip_removed;
        cache.expanded = expanded;
    }
    GalleryLayout out;
    out.section_y.fill(-1);
    float y = 20;
    for (int section = 0; section < kPageCount; ++section) {
        const auto &page = kPages[section];
        std::vector<int> hits;
        for (int i = page.first; i < page.first + page.count; ++i)
            if (card_matches(a, section, i))
                hits.push_back(i);
        out.counts[section] = int(hits.size());
        if (hits.empty())
            continue;
        out.section_y[section] = y;
        y += section_heading_height(ui, page, width);
        int columns =
            page.full || narrow ? 1 : std::max(1, int((width + kGridGap) / (page.min_column + kGridGap)));
        float cw = (width - kGridGap * (columns - 1)) / columns, row_h = 0;
        int col = 0;
        for (int index : hits) {
            bool span = kCards[index].wide && columns >= 2 && ui.width() >= 1080;
            int slots = span ? 2 : 1;
            if (col + slots > columns) {
                y += row_h + kGridGap;
                col = 0;
                row_h = 0;
            }
            float w = span ? 2 * cw + kGridGap : cw;
            // 关于页没有标题带与面板，高度就是内容本身；其余卡片要加上标题带
            // 和底部内边距，测量宽度也比绘制宽度少 32（card_body 的左右内边距）。
            const CardId cid = kCards[index].id;
            float h = cid == About ? body_height(ui, a, cid, w) + 8
                                   : kCardBodyY + body_height(ui, a, cid, w - 32) + kCardBottom;
            out.cards.push_back({index, section, {float(col) * (cw + kGridGap), y, w, h}});
            row_h = std::max(row_h, h);
            col += slots;
            if (col == columns) {
                y += row_h + kGridGap;
                col = 0;
                row_h = 0;
            }
        }
        if (col)
            y += row_h + kGridGap;
        y += kSectionGap - kGridGap;
    }
    out.height = y + kContentBottomPad;
    return out;
}
float nav_item_y(int page) {
    float y = kNavTop;
    const char *group = "";
    for (int i = 0; i <= page; ++i) {
        if (std::strcmp(group, kPages[i].group) != 0) {
            if (i)
                y += 14;
            y += 24;
            group = kPages[i].group;
        }
        if (i == page)
            return y + kNavStep / 2;
        y += kNavStep;
    }
    return y;
}
void draw_nav(Ui &ui, App &a, const GalleryLayout &layout) {
    Rect nav{0, 0, kNavW, ui.height()};
    ui.fill_rect(nav, ui.theme().sidebar_bg);
    ui.separator({kNavW - 1, 0, 1, ui.height()});
    const Color icon_tint = sidebar_icon_tint(a);
    ui.system_icon(SystemIcon::Navigation, {22, 27, 22, 22}, icon_tint);
    label(ui, "aino", {58, 21, 142, 23}, 15, false, 600);
    label(ui, "组件总览 · 48 项", {58, 44, 142, 18}, 11, true);
    if (ui.width() <= 900 && icon(ui, SystemIcon::Close, "关闭侧边栏", {212, 20, 28, 28}, Style().ghost())) {
        a.nav_open = false;
        ui.request_animation_frame();
    }
    const Rect footer{14, ui.height() - kFooterBottom - kFooterH, kNavW - 28, kFooterH};
    const Rect list{12, kNavTop, kNavW - 24, std::max(40.f, footer.y - 16 - kNavTop)};
    {
        const float height = nav_item_y(kPageCount - 1) + kNavStep / 2 - kNavTop;
        auto sc = ui.scroll(list, height);
        if (a.nav_page != a.page || a.nav_view_height != list.h) {
            const float top = nav_item_y(a.page) - kNavStep / 2;
            if (top - sc.offset < list.y)
                sc.to(top - list.y);
            else if (top + kNavStep - sc.offset > list.bottom())
                sc.to(top + kNavStep - list.bottom());
            a.nav_page = a.page;
            a.nav_view_height = list.h;
        }
        a.nav_offset = sc.offset;
        const char *group = "";
        float y = kNavTop - sc.offset;
        for (int i = 0; i < kPageCount; ++i) {
            if (std::strcmp(group, kPages[i].group) != 0) {
                if (i)
                    y += 14;
                label(ui, kPages[i].group, {22, y, 206, 24}, 10.5f, true, 600);
                y += 24;
                group = kPages[i].group;
            }
            Rect row{12, y, 228, kNavStep};
            const bool active = a.page == i;
            const Color fg = ui.theme().label;
            if (ui.nav_item(kPages[i].name, active, row, Style().font(13).padding(34))) {
                a.query.clear();
                a.pending_anchor = i;
                a.page = i;
                if (ui.width() <= 900 && (ui.raw_input().released[0]
                    || ui.raw_input().key_pressed[aino::KEY_ENTER]
                    || ui.raw_input().key_pressed[aino::KEY_SPACE]))
                    a.nav_open = false;
                ui.request_animation_frame();
            }
            ui.system_icon(kPages[i].icon, {22, y + (kNavStep - 16) / 2, 16, 16}, icon_tint);
            char count[12];
            // 关于页不是组件列表，右侧那栏给破折号，别写「01」。
            if (i == kAboutPage)
                std::snprintf(count, sizeof(count), "—");
            else
                std::snprintf(count, sizeof(count), "%02d", layout.counts[i]);
            ui.draw_text(count, {204, y, 22, kNavStep}, fg.scaled_alpha(.65f), Style().font(10.5f).right());
            y += kNavStep;
        }
    }
    ui.panel(footer, Style().background(a.dark ? ui.theme().card_bg : ui.theme().control_bg).corner(12));
    label(ui, "外观", {footer.x + 16, footer.y + 8, 34, 28}, 11, true);
    Rect modes{70, footer.y + 8, 152, 28};
    well(ui, modes);
    const SystemIcon appearance_icons[] = {SystemIcon::Moon, SystemIcon::Sun, SystemIcon::Auto};
    for (int i = 0; i < 3; ++i) {
        Rect r{modes.x + 2 + i * 50.f, modes.y + 2, 48, 24};
        if (a.appearance == i)
            ui.fill_rect(r, ui.theme().fill_hover, 6);
        const char *hint = i == 0 ? "深色" : i == 1 ? "浅色" : "跟随系统";
        if (icon(ui, appearance_icons[i], hint, r, Style().ghost()))
            set_appearance(ui, a, i);
    }
    label(ui, "强调色", {footer.x + 16, footer.y + 44, footer.w - 32, 20}, 11, true);
    for (int i = 0; i < 8; ++i) {
        const Rect cell{footer.x + 16 + i * 24.f, footer.y + 70, 24, 24};
        const Color color = accent_color(i, a.dark);
        if (ui.button("", cell, Style().ghost().corner(12)))
            set_accent(ui, a, i);
        ui.fill_circle(cell.cx(), cell.cy(), 8, color);
        if (!a.custom_accent && a.well == i)
            ui.stroke_rect(Rect::centered(cell.cx(), cell.cy(), 21, 21), color, 10.5f, 1.5f);
        ui.tooltip(cell, kAccentNames[i]);
    }
}
void draw_toolbar(Ui &ui, App &a, const GalleryFrame &frame) {
    if (frame.narrow) {
        if (icon(ui, SystemIcon::List, "显示侧边栏", frame.menu, Style().ghost())) {
            a.nav_open = !a.nav_open;
        }
    }
    label(ui, "组件", frame.title, 26, false, 700);
    ui.draw_text(kGalleryCaption, frame.caption, ui.theme().label2, Style().font(13).wrap_text());
    const auto search_id =
        ui.impl->widget_id("input", frame.search, 0, uint64_t(reinterpret_cast<uintptr_t>(&a.query)));
    const auto search_focus = reinterpret_cast<void *>(uintptr_t(search_id));
    const bool overlay_open =
        (frame.narrow && a.nav_open) || a.date_open || a.color_open || a.dlg || a.confirm;
    if (!overlay_open && (ui.input().ctrl_of('F') || (ui.input().key_pressed['F'] && ui.input().super())))
        ui.set_focus(search_focus);
    if (!overlay_open && ui.focused_id() == search_focus && ui.input().key_pressed[aino::KEY_ESC]) {
        a.query.clear();
        a.pending_anchor = -1;
    }
    if (ui.search_field(&a.query, frame.search, Style().hint("搜索组件…").font(12))) {
        a.pending_anchor = -1;
    }
    ui.tooltip(frame.search, "搜索所有组件 · Ctrl+F / ⌘F");
}
void draw_card(Ui &ui, App &a, const Card &card, Rect r) {
    // 关于页自带版面（居中一栏），没有分组标题带和外层面板，整块交给它自己画。
    if (card.id == About) {
        draw_body(ui, a, card.id, r);
        return;
    }
    // 分组标题用次级文字色：macOS 设置里卡片上方的组名是灰的，和行标题拉开层次。
    // 用正文色会和卡片里的标题抢注意力（截图比对时最明显的一处）。
    label(ui, card.name, {r.x + 2, r.y + 2, r.w - 4, 22}, 13, true, 600);
    ui.panel({r.x, r.y + 22 + kCardTitleGap, r.w, r.h - 22 - kCardTitleGap},
             Style()
                 .background(ui.theme().window_bg.luminance() < .5f ? ui.theme().card_bg : ui.theme().control_bg)
                 .corner(12));
    draw_body(ui, a, card.id, card_body(r));
}
void draw_content(Ui &ui, App &a, const GalleryLayout &layout, const GalleryFrame &frame) {
    const Rect view = frame.viewport;
    const Rect column = frame.column;
    auto sc = ui.scroll(view, layout.height);
    if (a.query != a.previous_query) {
        sc.to(0);
        a.previous_query = a.query;
    }
    if (a.pending_anchor >= 0 && a.pending_anchor < kPageCount && layout.section_y[a.pending_anchor] >= 0) {
        int index = a.pending_anchor;
        sc.to(std::max(0.f, layout.section_y[index] - 8));
        a.pending_anchor = -1;
    }
    a.content_offset = sc.offset;
    a.content_height = layout.height;
    a.content_view = view;
    a.section_y = layout.section_y;
    a.visible_cards = 0;
    a.card_rects.fill({});
    int active = -1;
    for (int i = 0; i < kPageCount; ++i)
        if (layout.section_y[i] >= 0 && layout.section_y[i] <= sc.offset + 28)
            active = i;
    if (sc.offset > 0 && sc.offset >= sc.max_offset - 1)
        for (int i = 0; i < kPageCount; ++i)
            if (layout.section_y[i] >= 0)
                active = i;
    if (active >= 0)
        a.page = active;
    if (layout.cards.empty()) {
        const float y = view.y + std::max(40.f, view.h * .3f);
        ui.draw_text("没有匹配的组件", {column.x, y, column.w, 32}, ui.theme().label,
                     Style().font(18).center());
        ui.draw_text("试试 button、颜色、日历或其他名称", {column.x, y + 40, column.w, 26}, ui.theme().label3,
                     Style().font(12).center());
        if (ui.button("清除搜索", {column.cx() - 48, y + 82, 96, 30}, Style().secondary())) {
            a.query.clear();
            a.pending_anchor = -1;
            ui.request_animation_frame();
        }
        return;
    }
    for (int section = 0; section < kPageCount; ++section) {
        if (layout.section_y[section] < 0)
            continue;
        float y = view.y + layout.section_y[section] - sc.offset;
        const auto &p = kPages[section];
        if (y + section_heading_height(ui, p, column.w) < view.y || y > view.bottom())
            continue;
        // 关于页的右上是版本号而不是「1 个组件」—— 那一栏本来就不该有组件计数。
        const std::string count = section == kAboutPage ? std::string("v") + AINO_VERSION
                                                        : std::to_string(layout.counts[section]) + " 个组件";
        const float count_width = ui.text_width(count, 12);
        label(ui, p.name, {column.x + 2, y, column.w - count_width - 16, 28}, 22, false, 600);
        const float description_height =
            section_heading_height(ui, p, column.w) - 28 - kHeadingGap - kHeaderGap;
        ui.draw_text(p.desc, {column.x + 2, y + 28 + kHeadingGap, column.w - 4, description_height},
                     ui.theme().label2, Style().font(12).wrap_text().top());
        ui.draw_text(count, {column.right() - count_width - 2, y + 4, count_width, 24}, ui.theme().label2,
                     Style().font(12).right());
    }
    for (const auto &placed : layout.cards) {
        Rect r = placed.rect;
        r.x += column.x;
        r.y += view.y - sc.offset;
        a.card_rects[kCards[placed.index].id] = r;
        if (r.bottom() < view.y - 18 || r.y > view.bottom() + 18)
            continue;
        ++a.visible_cards;
        draw_card(ui, a, kCards[placed.index], r);
    }
}
void draw_overlays(Ui &ui, App &a, float y) {
    for (size_t i = 0; i < a.notices.size(); ++i) {
        auto &n = a.notices[i];
        Rect r{std::max(12.f, ui.width() - 324), y, std::min(300.f, ui.width() - 24), 54};
        ui.toast("", r);
        Color c = n.kind == 0 ? ui.theme().green : n.kind == 1 ? ui.theme().tint : ui.theme().red;
        ui.fill_circle(r.x + 18, r.cy(), 4, c);
        label(ui, n.message, {r.x + 34, r.y + 7, r.w - 68, 40}, 12);
        if (icon(ui, SystemIcon::Close, "关闭通知", {r.right() - 30, r.y + 13, 26, 26}, Style().ghost()))
            n.dismissed = true;
        y += 64;
    }
    if (a.dlg || a.confirm) {
        const float dialog_w = std::min(320.f, ui.width() - 32);
        const float dialog_h = 176.f;
        Rect r{(ui.width() - dialog_w) / 2, (ui.height() - dialog_h) / 2, dialog_w, dialog_h};
        bool danger = a.confirm;
        bool *open = danger ? &a.confirm : &a.dlg;
        if (ui.alert_dialog(danger ? "删除此项目？" : "保存更改？",
                            danger ? "此操作无法撤销，请确认需要删除的内容。"
                                   : "你的设置已准备好，可以保存并继续。",
                            danger ? "删除" : "保存", "取消", open, r,
                            danger ? Style().destructive() : Style().background(ui.theme().popover_bg)))
            notify(ui, a, danger ? "项目已删除" : "设置已保存", danger ? 2 : 0);
    }
}
void build_ui(Ui &ui, App &a) {
    ui.set_theme(gallery_theme(a));
    ui.clear((ui.theme().window_bg.luminance() < .5f ? ui.theme().window_bg : aino::Color::hex(0xF5F5F7)));
    // 布局相关状态先结算，再测量；展开操作不会在当前帧挤入下一张卡片。
    if (a.pending_accordion >= 0) {
        a.expanded[a.pending_accordion] = !a.expanded[a.pending_accordion];
        a.pending_accordion = -1;
    }
    if (a.nav_open && ui.input().key_pressed[aino::KEY_ESC]) {
        a.nav_open = false;
    }
    a.notices.erase(std::remove_if(a.notices.begin(), a.notices.end(),
                                   [](const Notification &n) {
                                       return n.dismissed;
                                   }),
                    a.notices.end());
    const GalleryFrame frame = gallery_frame(ui);
    a.nav_w = frame.viewport.x;
    GalleryLayout layout = layout_gallery(ui, a, frame.column.w, frame.narrow);
    const std::string layout_query = a.query;
    if (!frame.narrow)
        draw_nav(ui, a, layout);
    draw_toolbar(ui, a, frame);
    if (a.query != layout_query)
        layout = layout_gallery(ui, a, frame.column.w, frame.narrow);
    draw_content(ui, a, layout, frame);
    if (frame.narrow && a.nav_open) {
        aino::Ui::Impl::SeqFrameEnd layer(ui.impl);
        ui.impl->gate_claim({0, 0, ui.width(), ui.height()}, aino::Ui::Impl::Z_FRAME_END);
        if (ui.input().pressed[0] && ui.input().mouse.x >= kNavW)
            a.nav_open = false;
        // 抽屉本帧已在最后绘制；闸门让背后控件在后续帧不再接收输入。
        draw_nav(ui, a, layout);
    }
    draw_overlays(ui, a, frame.viewport.y + 12);
}
int write_layout_report(Ui &ui, const App &a, const GalleryLayout &layout, float width, std::FILE *f) {
    int over = 0;
    std::fprintf(f, "# sections=%d cards=%d content_height=%.1f\n", kPageCount, int(layout.cards.size()),
                 layout.height);
    for (size_t i = 0; i < layout.cards.size(); ++i) {
        const auto &c = layout.cards[i];
        const bool about = kCards[c.index].id == About;
        const Rect local{0, 0, c.rect.w, c.rect.h};
        const Rect body = about ? local : card_body(local);
        Rect used;
        bool overflow = !std::isfinite(c.rect.x) || !std::isfinite(c.rect.y) || !std::isfinite(c.rect.w) ||
                        !std::isfinite(c.rect.h) || c.rect.x < -1 || c.rect.y < 0 ||
                        c.rect.right() > width + 1 || c.rect.bottom() > layout.height + 1 || body.w <= 0 ||
                        body.h <= 0;
        if (!overflow) {
            App measured = a;
            measured.date_open = measured.color_open = false;
            ui.begin_measure();
            draw_body(ui, measured, kCards[c.index].id, body);
            used = ui.end_measure();
            // 轴标签可进入内边距，但不能覆盖标题（y=16..38）或越出卡片。
            overflow = !std::isfinite(used.x) || !std::isfinite(used.y) || !std::isfinite(used.w) ||
                       !std::isfinite(used.h) || used.x < 0 || used.y < (about ? 0 : 38) ||
                       used.right() > c.rect.w || used.bottom() > c.rect.h;
        }
        for (size_t j = 0; j < i; ++j) {
            const Rect &other = layout.cards[j].rect;
            if (c.rect.x < other.right() - .1f && c.rect.right() > other.x + .1f &&
                c.rect.y < other.bottom() - .1f && c.rect.bottom() > other.y + .1f)
                overflow = true;
        }
        if (overflow)
            ++over;
        std::fprintf(f, "%s / %s: x=%.1f y=%.1f w=%.1f h=%.1f\n", kPages[c.section].name,
                     kCards[c.index].name, c.rect.x, c.rect.y, c.rect.w, c.rect.h);
        if (overflow)
            std::fprintf(f, "  OVERFLOW body=%.1fx%.1f used=(%.1f,%.1f)-(%.1f,%.1f)\n", body.w, body.h,
                         used.x, used.y, used.right(), used.bottom());
    }
    std::fprintf(f, "# over=%d total=%d\n", over, int(layout.cards.size()));
    return over;
}
void dump_layout_report(Ui &ui, App &a, float width, bool narrow) {
    const char *path = std::getenv("AINO_LAYOUT_REPORT");
    if (!path || !*path)
        return;
    std::FILE *f = std::fopen(path, "w");
    if (!f)
        return;
    const auto layout = layout_gallery(ui, a, width, narrow);
    write_layout_report(ui, a, layout, width, f);
    std::fclose(f);
}

void open_material_window(const std::shared_ptr<MaterialEditor> &state, aino::Theme theme) {
    if (state->open)
        return;
    state->open = true;
    aino::WindowConfig cfg;
#if !defined(AINO_PLATFORM_WINDOWS)
    cfg.icon_path = aino::executable_directory() + "aino_icon.png";
#endif
    cfg.width = cfg.min_width = 460;
    cfg.height = cfg.min_height = 340;
    cfg.title = "新建素材";
    cfg.center = true;
    state->window = std::make_unique<aino::Window>(cfg);
    auto &win = *state->window;
    if (win.ok()) {
        win.set_theme(theme);
        state->name.clear();
        state->description.clear();
        win.set_frame_callback([editor = state.get()](Ui &ui) {
            auto *state = editor;
            auto &win = *state->window;
            auto &name = state->name;
            auto &description = state->description;
            ui.clear(ui.theme().window_bg);
            auto col = ui.vbox({0, 0, ui.width(), ui.height()}, 8, 24);
            ui.heading("新建素材", col.next(28), Style().left());
            ui.label("名称", col.next(18), Style().left());
            ui.input(&name, col.next(26), Style().hint("素材名称"));
            col.skip(4);
            ui.label("说明", col.next(18), Style().left());
            ui.textarea(&description, col.next(72), Style().hint("可选"));
            const Rect row(24, ui.height() - 52, ui.width() - 48, 28);
            if (ui.button("取消", {row.right() - 168, row.y, 76, row.h}, Style().outline()) ||
                ui.input().key_pressed[aino::KEY_ESC]) {
                win.close();
                if (state->parent)
                    state->parent->wake();
                return;
            }
            Style create;
            const bool has_name = name.find_first_not_of(" \t\r\n") != std::string::npos;
            if (!has_name)
                create.off();
            if (ui.button("创建", {row.right() - 80, row.y, 80, row.h}, create)) {
                state->created_name = name;
                state->created_description = description;
                if (state->parent)
                    state->parent->wake();
                win.close();
            }
        });
    } else
        state->open = false;
}

void collect_material(App &app) {
    if (app.material_editor->window && app.material_editor->window->should_close()) {
        app.material_editor->window.reset();
        app.material_editor->open = false;
    }
    if (!app.material_editor->created_name.empty()) {
        app.material_name = std::move(app.material_editor->created_name);
        app.material_description = std::move(app.material_editor->created_description);
        app.material_editor->created_name.clear();
        app.material_editor->created_description.clear();
    }
}

} // namespace

// AINO_START_PAGE=<序号|名字> 指定初始分类，供截图与冒烟测试使用。
int start_page_from_env() {
    const char *sp = std::getenv("AINO_START_PAGE");
    if (!sp || !*sp)
        return 0;
    if (const int n = std::atoi(sp); n > 0 && n < kPageCount)
        return n;
    for (int i = 0; i < kPageCount; ++i) {
        if (std::string(kPages[i].name) == sp || std::string(kPages[i].anchor) == sp)
            return i;
    }
    return 0;
}

// AINO_SHOT_BMP=<路径> 将后备缓冲保存为 24bit BMP，供无桌面的环境抓取渲染结果。
void dump_canvas_bmp(aino::Window &win, const char *path) {
    // 条带或轮换缓冲需要先还原上一帧完整像素。
    aino::Canvas &cv = win.ui().impl->raster();
    if (!cv.px || cv.w <= 0 || cv.h <= 0 || cv.stride <= 0)
        return;
    std::FILE *f = std::fopen(path, "wb");
    if (!f)
        return;
    const int w = cv.w, h = cv.h;
    const int pad = (4 - (w * 3) % 4) % 4;
    const int row = w * 3 + pad;
    const uint32_t data = uint32_t(row) * uint32_t(h);
    const uint32_t file = 54u + data, off = 54u, bisize = 40u;
    const uint16_t planes = 1, bpp = 24;
    uint8_t hd[54] = {};
    hd[0] = 'B';
    hd[1] = 'M';
    std::memcpy(&hd[2], &file, 4);
    std::memcpy(&hd[10], &off, 4);
    std::memcpy(&hd[14], &bisize, 4);
    std::memcpy(&hd[18], &w, 4);
    std::memcpy(&hd[22], &h, 4);
    std::memcpy(&hd[26], &planes, 2);
    std::memcpy(&hd[28], &bpp, 2);
    std::memcpy(&hd[34], &data, 4);
    std::fwrite(hd, 1, 54, f);
    std::vector<uint8_t> line(size_t(row), 0);
    for (int y = h - 1; y >= 0; --y) { // BMP 自下而上
        const uint8_t *src = &cv.px[size_t(y) * size_t(cv.stride)];
        for (int x = 0; x < w; ++x) {
            line[size_t(x) * 3u + 0u] = src[size_t(x) * 4u + aino::detail::CH_B];
            line[size_t(x) * 3u + 1u] = src[size_t(x) * 4u + aino::detail::CH_G];
            line[size_t(x) * 3u + 2u] = src[size_t(x) * 4u + aino::detail::CH_R];
        }
        std::fwrite(line.data(), 1, line.size(), f);
    }
    std::fclose(f);
    std::fprintf(stderr, "[gallery] 已写出 %s（%dx%d）\n", path, w, h);
}

static const char *app_name_from_env() {
    static std::string name;
    if (name.empty()) {
        const char *p = std::getenv("AINO_START_PAGE");
        name = p ? p : "按钮";
    }
    return name.c_str();
}

int main() {
    aino::WindowConfig cfg;
#if !defined(AINO_PLATFORM_WINDOWS)
    cfg.icon_path = aino::executable_directory() + "aino_icon.png";
#endif
    cfg.width = 1180;
    cfg.height = 760;
    cfg.min_width = 640;
    cfg.min_height = 480;
    cfg.title = "aino components";
    aino::Window win(cfg);
    if (!win.ok())
        return 1;
    App app;
    std::string icon_error;
#if defined(AINO_PLATFORM_WINDOWS)
    if (!app.icon.load_resource(2, &icon_error))
#else
    if (!app.icon.load(aino::executable_directory() + "aino_icon.png", &icon_error))
#endif
        std::fprintf(stderr, "[gallery] %s\n", icon_error.c_str());
    app.material_editor->parent = &win;
    app.page = start_page_from_env();
    app.pending_anchor = app.page;
    if (const char *open = std::getenv("AINO_OPEN")) {
        app.date_open = std::strcmp(open, "calendar") == 0;
        app.color_open = std::strcmp(open, "color") == 0;
        app.dlg = std::strcmp(open, "dialog") == 0;
    }
    // 截图可预设搜索词与侧栏状态。
    if (const char *q = std::getenv("AINO_QUERY"))
        app.query = q;
    if (const char *n = std::getenv("AINO_NAV"))
        app.nav_open = std::atoi(n) != 0;
    app.nav_w = app.nav_open ? kNavW : 0.0f;
    auto draw_gallery = [&](Ui &ui) {
        collect_material(app);
        build_ui(ui, app);
        if (app.open_material) {
            app.open_material = false;
            open_material_window(app.material_editor, ui.theme());
        }
    };
    // AINO_BENCH=N 连续绘制 N 帧，将绘制耗时写入 AINO_FRAME_LOG。
    if (const char *bn = std::getenv("AINO_BENCH")) {
        const int n = std::max(1, std::atoi(bn));
        std::FILE *out = nullptr;
        if (const char *fl = std::getenv("AINO_FRAME_LOG"))
            if (!(fl[0] == '1' && fl[1] == 0))
                out = std::fopen(fl, "w");
        std::vector<double> us;
        us.reserve(size_t(n));
        int draws = 0;
        // 前 3 帧丢掉：首帧要建字形缓存、量布局，不代表稳态
        for (int i = 0; i < n + 3; ++i) {
            if (!win.poll()) {
                if (out)
                    std::fclose(out);
                return 2;
            }
            const auto t0 = std::chrono::steady_clock::now();
            win.render([&](Ui &ui) {
                draw_gallery(ui);
                ++draws;
            });
            const auto t1 = std::chrono::steady_clock::now();
            if (i >= 3)
                us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
        }
        if (draws != n + 3) {
            if (out)
                std::fclose(out);
            return 3;
        }
        std::sort(us.begin(), us.end());
        auto pct = [&](double p) {
            return us[size_t(p * double(us.size() - 1))] / 1000.0;
        };
        double sum = 0.0;
        for (double v : us)
            sum += v;
        const double mean = sum / double(us.size()) / 1000.0;
        std::fprintf(out ? out : stderr,
                     "bench %s  n=%d  draws=%d\n  均 %.2f ms (%.0f fps)  p50 %.2f  p95 %.2f  "
                     "最差 %.2f\n",
                     app_name_from_env(), int(us.size()), draws, mean, 1000.0 / mean, pct(0.50), pct(0.95),
                     us.back() / 1000.0);
        if (out) {
            std::fflush(out);
            std::fclose(out);
        }
        return 0;
    }
    // AINO_BENCH_RUN=N 在主循环中记录 N 帧的开始时间，包含帧率节流。
    int bench_run = 0;
    if (const char *br = std::getenv("AINO_BENCH_RUN"))
        bench_run = std::max(2, std::atoi(br));
    std::vector<double> stamp;
    bool dumped = false;
    int frames = 0;
    // 截图在下一帧读取后备缓冲，确保包含帧末绘制的浮层。
    // AINO_CHILD_AT 指定打开素材子窗口的帧数，供多窗口回归使用。
    int child_at = -1;
    if (const char *ca = std::getenv("AINO_CHILD_AT"))
        child_at = std::atoi(ca);
    bool child_fired = false;
    const char *shot = std::getenv("AINO_SHOT_BMP");
    const bool shot_every = std::getenv("AINO_SHOT_EVERY") != nullptr;
    bool shot_pending = false;
    win.run([&](Ui &ui) {
        if (!dumped) {
            dumped = true;
            const auto frame = gallery_frame(ui);
            dump_layout_report(ui, app, frame.column.w, frame.narrow);
        }
        if (shot && shot_pending && (shot_every || frames >= 2)) {
            dump_canvas_bmp(win, shot);
            shot_pending = false;
        }
        draw_gallery(ui);
        if (child_at >= 0 && !child_fired && frames + 1 >= child_at) {
            child_fired = true;
            open_material_window(app.material_editor, ui.theme());
        }
        ++frames;
        shot_pending = true;
        if (bench_run > 0) {
            static const auto t_start = std::chrono::steady_clock::now();
            const auto t = std::chrono::steady_clock::now();
            stamp.push_back(std::chrono::duration<double, std::milli>(t - t_start).count());
            if (int(stamp.size()) < bench_run) {
                ui.set_animating(true);
            } else {
                ui.set_animating(false);
                std::FILE *out = stderr;
                std::FILE *f = nullptr;
                if (const char *fl = std::getenv("AINO_FRAME_LOG"))
                    if (!(fl[0] == '1' && fl[1] == 0))
                        f = std::fopen(fl, "a"); // 追加：别盖掉帧日志
                if (f)
                    out = f;
                std::fprintf(out, "bench-run %s  n=%d\n", app_name_from_env(), int(stamp.size()));
                double prev = 0.0, sum = 0.0, worst = 0.0;
                int over20 = 0, over33 = 0;
                for (double v : stamp) {
                    const double d = v - prev;
                    prev = v;
                    if (d <= 0.0)
                        continue;
                    sum += d;
                    if (d > worst)
                        worst = d;
                    if (d > 20.0)
                        ++over20;
                    if (d > 33.0)
                        ++over33;
                }
                const int n = int(stamp.size()) - 1;
                std::fprintf(out,
                             "  帧间隔 均 %.2f ms (%.1f fps)  最差 %.2f ms  >20ms %d "
                             "帧  >33ms %d 帧\n",
                             sum / n, 1000.0 * n / sum, worst, over20, over33);
                std::fprintf(out, "  序列 ms:");
                for (size_t i = 1; i < stamp.size() && i < 41; ++i)
                    std::fprintf(out, " %.0f", stamp[i] - stamp[i - 1]);
                std::fprintf(out, "\n");
                if (f) {
                    std::fflush(f);
                    std::fclose(f);
                }
                win.close();
            }
        }
    });
    app.material_editor->parent = nullptr;
    return 0;
}
