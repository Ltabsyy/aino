// =============================================================================
//  aino 示例 —— 简单记事本
//
//  一个接近 Windows 记事本的最小文本编辑器：新建、打开、保存，以及
//  Ctrl+N / Ctrl+O / Ctrl+S 快捷键。
//
//  构建：cmake --build build --config Release --target aino_notepad
// =============================================================================
#define AINO_IMPLEMENTATION
#include "../aino.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#if defined(AINO_PLATFORM_WINDOWS)
#    include <commdlg.h>
#    include <shellapi.h>
#endif

using aino::Rect;
using aino::Style;

namespace {

struct NotepadApp {
    std::string text;
    std::string path;
    std::string status = "就绪";
    bool dirty = false;
};

#if defined(AINO_PLATFORM_WINDOWS)
std::wstring wide_from_utf8(const std::string& value) {
    if (value.empty())
        return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, value.data(), int(value.size()), nullptr, 0);
    std::wstring result(size_t(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), int(value.size()), result.data(), length);
    return result;
}

std::string utf8_from_wide(const wchar_t* value) {
    if (!value)
        return {};
    const int count = int(wcslen(value));
    const int length = WideCharToMultiByte(CP_UTF8, 0, value, count, nullptr, 0, nullptr, nullptr);
    std::string result(size_t(length), '\0');
    if (length)
        WideCharToMultiByte(CP_UTF8, 0, value, count, result.data(), length, nullptr, nullptr);
    return result;
}

bool choose_file(NotepadApp& app, bool save) {
    wchar_t filename[MAX_PATH] = {};
    if (!app.path.empty()) {
        const std::wstring existing = wide_from_utf8(app.path);
        wcsncpy_s(filename, MAX_PATH, existing.c_str(), _TRUNCATE);
    }
    OPENFILENAMEW dialog = {};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile = filename;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0\0";
    dialog.lpstrDefExt = L"txt";
    dialog.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)))
        return false;
    app.path = utf8_from_wide(filename);
    return !app.path.empty();
}
#else
bool choose_file(NotepadApp&, bool) {
    return false;
}
#endif

bool load_file(NotepadApp& app, const std::string& path) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file)
        return false;
    app.text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    app.path = path;
    app.dirty = false;
    app.status = "已打开";
    return true;
}

bool save_file(NotepadApp& app) {
    if (app.path.empty() && !choose_file(app, true))
        return false;
    std::ofstream file(std::filesystem::u8path(app.path), std::ios::binary | std::ios::trunc);
    if (!file)
        return false;
    file.write(app.text.data(), std::streamsize(app.text.size()));
    if (!file)
        return false;
    app.dirty = false;
    app.status = "已保存";
    return true;
}

void draw_notepad(aino::Ui& ui, NotepadApp& app) {
    const auto& th = ui.theme();
    const float toolbar_h = 52;
    ui.clear(th.window_bg.luminance() < .5f ? th.window_bg : aino::Color::hex(0xF5F5F7));

    const Rect editor(14, toolbar_h + 14, ui.width() - 28, ui.height() - toolbar_h - 28);
    if (ui.textarea(&app.text, editor, Style().font(14).wrap_text().background(th.control_bg))) {
        app.dirty = true;
        app.status = "正在编辑";
    }

    ui.fill_rect({0, 0, ui.width(), toolbar_h}, th.control_bg);
    ui.separator({0, toolbar_h - 1, ui.width(), 1});
    const Rect button_area(16, 10, 66, 30);
    if (ui.button("新建", button_area, Style().secondary())) {
        app.text.clear();
        app.path.clear();
        app.dirty = false;
        app.status = "新建文档";
    }
    if (ui.button("打开", {button_area.right() + 8, 10, 66, 30}, Style().secondary())) {
        NotepadApp loaded = app;
        if (choose_file(loaded, false)) {
            if (load_file(loaded, loaded.path))
                app = std::move(loaded);
            else
                app.status = "打开失败";
        }
    }
    if (ui.button("保存", {button_area.right() + 82, 10, 66, 30}, Style().primary()))
        app.status = save_file(app) ? "已保存" : "保存失败";

    const std::string name = app.path.empty() ? "无标题.txt" : app.path;
    ui.draw_text((app.dirty ? "* " : "") + name, {button_area.right() + 170, 10, ui.width() - 360, 30},
                 th.label2, Style().font(12).middle().left());
    ui.draw_text(app.status, {ui.width() - 170, 10, 150, 30}, th.label2, Style().font(11).middle().right());

    const auto& input = ui.input();
    if (input.ctrl_of('N')) {
        app.text.clear();
        app.path.clear();
        app.dirty = false;
        app.status = "新建文档";
    } else if (input.ctrl_of('O')) {
        NotepadApp loaded = app;
        if (choose_file(loaded, false) && load_file(loaded, loaded.path))
            app = std::move(loaded);
        else if (!loaded.path.empty())
            app.status = "打开失败";
    } else if (input.ctrl_of('S')) {
        app.status = save_file(app) ? "已保存" : "保存失败";
    }
}

} // namespace

int main() {
    aino::WindowConfig cfg;
    cfg.width = 900;
    cfg.min_width = 480;
    cfg.height = 620;
    cfg.min_height = 360;
    cfg.title = "aino · 记事本";
#if !defined(AINO_PLATFORM_WINDOWS)
    cfg.icon_path = aino::executable_directory() + "aino_icon.png";
#endif
    aino::Window win(cfg);
    if (!win.ok())
        return 1;

    NotepadApp app;
#if defined(AINO_PLATFORM_WINDOWS)
    // 允许将文件拖到可执行文件上打开。与文件对话框使用相同的 Unicode 路径。
    int argc = 0;
    if (auto args = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        if (argc == 2 && !load_file(app, utf8_from_wide(args[1])))
            app.status = "打开失败";
        LocalFree(args);
    }
#endif
    win.run([&](aino::Ui& ui) { draw_notepad(ui, app); });
    return 0;
}
