// 侧栏导航与通知设置
// 构建：cmake --build build --config Release --target aino_sidebar_demo
// 作者：sudoevolve <sudoevolve@gmail.com>

#define AINO_IMPLEMENTATION
#include "../aino.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

using aino::Color;
using aino::Rect;
using aino::Stack;
using aino::Style;
using aino::SystemIcon;
using aino::Theme;
using aino::Ui;
using aino::Vec2;

namespace {

constexpr float kSidebarWidth = 200;
constexpr float kRowHeight = 64;
constexpr float kRowInset = 16;

enum Page { Overview, Settings, About };

struct SidebarApp {
    Page page = Overview;
    int appearance = 0;
    bool notify = true;
    bool sound = true;
    bool preview = true;
};

struct PageInfo {
    const char* title;
    const char* description;
    SystemIcon icon;
    float content_height;
};

constexpr PageInfo kPages[] = {
    {"概览", "你的应用，一切就绪。", SystemIcon::Card, 450},
    {"设置", "让应用按照你的习惯工作。", SystemIcon::Settings, 604},
    {"关于", "轻巧的界面，熟悉的体验。", SystemIcon::Info, 450},
};

// 侧栏和关于页共用图标、标题和副标题。
void draw_brand(Ui& ui, Rect box, const char* title, const char* subtitle) {
    const auto& theme = ui.theme();
    auto row = ui.hbox(box, 12);
    auto logo = row.vbox(32);
    logo.skip(2);
    const Rect icon = logo.next(32);
    const Rect symbol = icon.inset(7);
    const Color background = theme.tint.scaled_alpha(0.13f);
    ui.fill_rect(icon, background, 8);
    ui.system_icon(SystemIcon::Navigation, symbol, theme.tint);

    auto labels = ui.vbox(row.fill(), 2);
    Style title_style;
    title_style.font(16);
    title_style.semi_bold();
    ui.label(title, labels.next(23), title_style);

    Style subtitle_style;
    subtitle_style.font(11);
    ui.draw_text(subtitle, labels.next(17), theme.label2, subtitle_style);
}

void draw_sidebar(Ui& ui, SidebarApp& app, Rect sidebar) {
    const auto& theme = ui.theme();
    Rect body = sidebar.inset(10, 0);
    ui.fill_rect(sidebar, theme.sidebar_bg);
    ui.separator(sidebar.cut_right(1));

    body.cut_bottom(16);
    const Rect footer = body.cut_bottom(20);
    auto content = ui.vbox(body);
    content.skip(24);
    const Rect brand = content.next(44);
    draw_brand(ui, brand.inset(10, 0), "我的应用", "aino workspace");

    content.skip(28);
    const Rect heading = content.next(20);
    Style heading_style;
    heading_style.font(11);
    heading_style.semi_bold();
    ui.draw_text("工作空间", heading.inset(10, 0), theme.label2, heading_style);

    content.skip(8);
    auto items = ui.vbox(content.fill(), 4);
    Style item_style;
    item_style.padding(36);
    for (Page page : {Overview, Settings, About}) {
        const auto& info = kPages[page];
        const Rect row = items.next(32);
        if (ui.nav_item(info.title, app.page == page, row, item_style)) {
            app.page = page;
        }

        Rect inner = row.inset(12, 0);
        const Rect icon = inner.cut_left(16);
        const Color tint = app.page == page ? theme.tint : theme.label2;
        ui.system_icon(info.icon, icon.center_y(16), tint);
    }

    Style version_style;
    version_style.font(11);
    ui.draw_text("aino · " AINO_VERSION, footer.inset(10, 0), theme.label2, version_style);
}

// 分组标题在卡片外，返回的矩形留给组内各行。
Rect draw_group(Ui& ui, Stack& content, const char* title, float height) {
    const auto& theme = ui.theme();
    const Rect title_row = content.next(24);
    const Rect title_box = title_row.inset(2, 0);
    Style title_style;
    title_style.semi_bold();
    ui.draw_text(title, title_box, theme.label2, title_style);

    content.skip(10);
    const Rect card = content.next(height);
    const Color background = theme.is_dark() ? theme.card_bg : theme.control_bg;
    Style card_style;
    card_style.background(background);
    card_style.corner(12);
    ui.panel(card, card_style);
    return card;
}

void draw_note(Ui& ui, Stack& content, const char* text) {
    content.skip(14);
    const Rect row = content.next(22);
    const Rect note = row.inset(2, 0);
    Style note_style;
    note_style.font(11);
    ui.draw_text(text, note, ui.theme().label2, note_style);
}

// 先给右侧控件留位置，再用剩余宽度绘制标题和说明。
Rect settings_row(Ui& ui, Rect row, Vec2 control_size, const char* title, const char* detail = nullptr) {
    Rect text = row.inset(kRowInset, 0);
    const Rect control_column = text.cut_right(control_size.x);
    const Rect control = control_column.center_y(control_size.y);
    text.cut_right(kRowInset);

    text = text.center_y(detail ? 44.0f : 24.0f);
    const Rect title_box = text.cut_top(24);
    ui.label(title, title_box);

    if (detail) {
        const Rect detail_box = text.cut_top(18);
        Style detail_style;
        detail_style.font(11);
        ui.draw_text(detail, detail_box, ui.theme().label2, detail_style);
    }
    return control;
}

void draw_row_separator(Ui& ui, Rect row) {
    const Rect bottom = row.cut_bottom(1);
    const Rect line = bottom.inset(kRowInset, 0);
    ui.separator(line);
}

void draw_toggle(Ui& ui, Rect& card, const char* title, const char* detail, bool& value) {
    const Rect row = card.cut_top(kRowHeight);
    const Rect control = settings_row(ui, row, {44, 20}, title, detail);
    ui.toggle(&value, control);
    if (card.h > 0) {
        draw_row_separator(ui, row);
    }
}

void draw_overview(Ui& ui, SidebarApp& app, Stack& content) {
    Rect card = draw_group(ui, content, "应用状态", 2 * kRowHeight);

    const Rect first = card.cut_top(kRowHeight);
    const Rect status = settings_row(ui, first, {92, 24}, "通知", "及时接收来自应用的新消息");
    const char* status_text = app.notify ? "已开启" : "已关闭";
    const Color color = app.notify ? ui.theme().green : ui.theme().label2;
    Style status_style;
    status_style.font(12);
    status_style.right();
    ui.draw_text(status_text, status, color, status_style);
    draw_row_separator(ui, first);

    const Rect manage = settings_row(ui, card, {92, 24}, "通知偏好", "声音、预览和外观");
    Style button_style;
    button_style.standard();
    if (ui.button("管理…", manage, button_style)) {
        app.page = Settings;
    }

    draw_note(ui, content, "你的偏好会在切换页面后保留。");
}

void draw_settings(Ui& ui, SidebarApp& app, Stack& content) {
    const Rect appearance = draw_group(ui, content, "外观", kRowHeight);
    const float width = std::min(176.0f, appearance.w * 0.44f);
    const Rect picker = settings_row(ui, appearance, {width, 24}, "应用外观");
    Style picker_style;
    picker_style.font(12);
    ui.segmented({"浅色", "深色"}, &app.appearance, picker, picker_style);

    content.skip(30);
    Rect notifications = draw_group(ui, content, "通知", 3 * kRowHeight);
    draw_toggle(ui, notifications, "允许通知", "接收应用的重要消息", app.notify);
    draw_toggle(ui, notifications, "播放提示音", "新消息到达时播放声音", app.sound);
    draw_toggle(ui, notifications, "显示消息预览", "在通知中显示消息内容", app.preview);
    draw_note(ui, content, "关闭通知后，声音与预览偏好仍会保留。");
}

void draw_about(Ui& ui, Stack& content) {
    const Rect card = draw_group(ui, content, "关于应用", 144);
    auto rows = ui.vbox(card);
    rows.skip(20);
    const Rect brand = rows.next(44);
    draw_brand(ui, brand.inset(20, 0), "aino", "单头文件 C++17 桌面 UI 库");

    rows.skip(21);
    const Rect divider = rows.next(1);
    ui.separator(divider.inset(kRowInset, 0));

    rows.skip(17);
    const Rect footer = rows.next(22);
    const auto columns = ui.hbox(footer.inset(20, 0));
    Style version_style;
    version_style.font(12);
    ui.label("版本 " AINO_VERSION, columns.part(0, 2), version_style);

    Style license_style = version_style;
    license_style.right();
    ui.draw_text("Apache-2.0", columns.part(1, 2), ui.theme().label2, license_style);
}

void draw_sidebar_app(Ui& ui, SidebarApp& app) {
    const auto& theme = ui.theme();
    const Color background = theme.is_dark() ? theme.window_bg : Color::hex(0xF5F5F7);
    ui.clear(background);

    Rect view(0, 0, ui.width(), ui.height());
    const Rect sidebar = view.cut_left(kSidebarWidth);
    draw_sidebar(ui, app, sidebar);

    // 按整页高度排版，滚动区域只决定当前可见的部分。
    const auto& page = kPages[app.page];
    auto scroll = ui.scroll(view, page.content_height);
    Rect page_box = view.inset(28, 0);
    page_box.h = page.content_height;
    const Rect column = page_box.center_x(std::min(680.0f, page_box.w));
    auto content = ui.vbox(column.offset(0, -scroll.y()));

    content.skip(34);
    const Rect title = content.next(36);
    Style title_style;
    title_style.font(26);
    ui.heading(page.title, title, title_style);

    content.skip(6);
    const Rect description = content.next(22);
    Style description_style;
    description_style.font(12);
    ui.draw_text(page.description, description, theme.label2, description_style);

    content.skip(38);
    switch (app.page) {
    case Overview:
        draw_overview(ui, app, content);
        break;
    case Settings:
        draw_settings(ui, app, content);
        break;
    case About:
        draw_about(ui, content);
        break;
    }
}

// 示例保留固定的次级灰阶，避免卡片和窗口底色改变文字层次。
Theme app_theme(bool dark) {
    Theme theme = dark ? Theme::dark() : Theme::light();
    theme.label2 = Color::hex(dark ? 0xA0A0A6 : 0x6E6E73);
    theme.label3 = Color::hex(dark ? 0x6E6E73 : 0x98989D);
    return theme;
}

} // namespace

int main() {
    aino::WindowConfig config;
    config.title = "aino · 侧边栏切换";
    config.width = 900;
    config.height = 680;
    config.min_width = 680;
    config.min_height = 480;
    config.anim_fps = 90.0f;
#if !defined(AINO_PLATFORM_WINDOWS)
    config.icon_path = aino::executable_directory() + "aino_icon.png";
#endif

    aino::Window window(config);
    if (!window.ok()) {
        return 1;
    }

    SidebarApp app;
    if (const char* value = std::getenv("AINO_DARK")) {
        app.appearance = std::strcmp(value, "0") != 0 ? 1 : 0;
    }
    window.set_theme(app_theme(app.appearance != 0));

    window.run([&](Ui& ui) {
        draw_sidebar_app(ui, app);
        window.set_theme(app_theme(app.appearance != 0));
    });
    return 0;
}
