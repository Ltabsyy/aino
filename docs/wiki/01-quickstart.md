# 01 · 快速开始

## 1. 接入

核心库是单个 `aino.hpp`，接入应用不要求使用 CMake，也不需要第三方 UI、图标库或资源文件。
在且仅在一个编译单元首次包含头文件前定义实现宏；其它编译单元只包含头文件。

```cpp
#define AINO_IMPLEMENTATION
#include "aino.hpp"
```

要求 C++17。源码和传给库的字符串统一使用 UTF-8，MSVC 请加 `/utf-8`。

## 2. 构建仓库示例

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Linux 默认使用 X11。纯 Wayland 使用独立构建目录：

```sh
cmake -S . -B build/wayland -DAINO_WAYLAND=ON
cmake --build build/wayland --parallel 2
env -u DISPLAY ./build/wayland/aino_gallery
```

无需 X11 链接库或 Wayland 开发头文件；运行库、输入法协议及桌面集成见
[原生 Wayland](15-wayland.md)。所有编译单元必须使用一致的后端宏。

CMake 自动扫描 `examples/*.cpp`，每个文件生成 `aino_<文件名>` 目标。
`AINO_BUILD_EXAMPLES` 在独立构建时默认 ON，作为 `add_subdirectory()` 子项目时默认 OFF；
只安装头文件和 CMake 包可配置 `-DAINO_BUILD_EXAMPLES=OFF`，不需要构建示例。
新增或删除顶层 `.cpp` 后，构建会触发重新配置；Visual Studio 可能需要重新加载后再构建一次。
也可先运行 `cmake -S . -B build` 立即更新目标，再构建。`.hpp` 不生成可执行文件。
每个 `.cpp` 应有独立入口，并在该文件中定义 `AINO_IMPLEMENTATION`。

| 源文件 | 目标 | 内容 |
|---|---|---|
| `gallery.cpp` | `aino_gallery` | 17 分类、48 张卡片（含磨砂面板）、搜索和素材子窗口 |
| `sidebar_demo.cpp` | `aino_sidebar_demo` | 侧栏导航与应用状态 |
| `pomodoro.cpp` | `aino_pomodoro` | 番茄钟、侧栏布局、专注与休息计时 |
| `primitives_demo.cpp` | `aino_primitives_demo` | 图形、阴影、裁剪、变换、系统图标和背景模糊 |
| `function_viewer.cpp` | `aino_function_viewer` | 函数曲线、自定义表达式、采样缓存 |

建议按 `sidebar_demo` → `primitives_demo` → `pomodoro` → `gallery` 的顺序阅读。
前两个示例适合复制起步；Gallery 是组件参考，函数显示器是完整应用示例。
应用持有业务状态，文件内的 `draw_*` 函数组织页面，`main` 只负责建窗与事件循环；
布局和样式保留在各示例内。常规应用使用公开 API，`impl`、`detail` 属于实现细节。

Visual Studio 多配置生成器的程序在 `build/Release/`，Ninja/Makefiles 通常在 `build/`。
可只构建一个目标：

```sh
cmake --build build --config Release --target aino_primitives_demo
```

Windows 回归构建入口 `python tools/build.py` 默认构建 Release 画廊，并将程序复制至
`build/aino_gallery.exe`。也支持 `--src examples/primitives_demo.cpp --out aino_primitives_demo.exe`。
脚本不会关闭正在运行的示例；输出文件被占用时请关闭对应窗口后再构建。

番茄钟默认暂停，支持专注、短休息、长休息，以及开始 / 暂停 / 继续 / 重置。
暂停后可调整各模式时长；完成后手动开始下一轮，完成次数只统计本次运行的专注。
计时使用 `steady_clock`，运行时后台每秒调用 `wake()`，暂停后停止定时唤醒；
窗口遮挡或帧延迟不会累计计时误差。工具栏按钮切换浅深外观，`AINO_DARK=1` 可深色启动。

函数显示器默认暂停，点击“动画”或在公式输入框外按空格开始 / 暂停。
滚轮缩放、拖动平移、双击或 `R` 复位视图；编辑公式时不会触发绘图快捷键。
曲线、导数和标量场网格在公式、参数、时间或视图变化时重新采样，移动准星及切换主题复用缓存。
缓存减少计算，不缓存整幅图像；暂停时鼠标交互仍会绘制当前画面。

### 发布时构建和运行回归

```sh
cmake -S . -B build/test -DCMAKE_BUILD_TYPE=Release -DAINO_BUILD_TESTS=ON
cmake --build build/test --config Release --parallel 2
ctest --test-dir build/test -C Release --output-on-failure --parallel 2
```

测试默认不构建。`headless` 标签是不创建原生窗口的数值/离屏/文件测试，`native` 标签需要桌面；
可用 `ctest --test-dir build/test -C Release -L headless` 单独运行前者。
Linux 的完整测试使用 `xvfb-run -a ctest --test-dir build/test --output-on-failure`。
原生窗口测试串行运行，并设有超时；每个测试的输出独立写入构建目录的 `test-output/`。
Windows GDI 夹具只在 Windows 编译，名称中出现 `macos` 不表示已验证 Cocoa 后端。
多编译单元链接契约、线程唤醒、编辑器交互、光栅等价性和画廊基准均纳入 CTest。

日常 push / PR 由 `.github/workflows/build.yml` 仅编译示例；
另安装到独立前缀，编译双编译单元消费者，检查 `aino::aino` 的包含和链接依赖传递。
发布或手动发布验收使用 `.github/workflows/regression.yml` 与发布工作流运行回归。
CI 配置存在不等于本地已经跑过其它平台。

发布也可使用统一入口 `python tools/regress.py --full --build-dir build/release-check`：
先运行上述 CMake/CTest 核心，再在 Windows 执行额外 IME、窗口与画廊检查。
Python 3.10+ 和桌面环境由验收机器提供；日常修改只编译受影响目标。

### 安装包接入

```sh
cmake -S . -B build/package -DAINO_BUILD_EXAMPLES=OFF
cmake --install build/package --prefix /path/to/aino-prefix
```

消费者设置 `CMAKE_PREFIX_PATH` 指向此前缀，然后使用：

```cmake
find_package(aino 0.5.4 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE aino::aino)
```

仍须在且仅在一个 `.cpp` 定义 `AINO_IMPLEMENTATION`。CMake 包的兼容范围为
0.5.4 起、同一 0.5 次版本且不高于当前版本；0.5.3 及更早的源码有已移除 API，不能自动接受。
`tools/probe/package_consumer/` 展示安装后的双编译单元接入方式。

## 3. 单独编译应用

| 工具链 | 命令 |
|---|---|
| MSVC | `cl /std:c++17 /utf-8 /EHsc /O2 /MT main.cpp user32.lib gdi32.lib ole32.lib windowscodecs.lib` |
| MinGW | `g++ -std=c++17 -O2 -mwindows -s -static main.cpp -o app.exe -lgdi32 -luser32 -lole32 -lwindowscodecs` |
| GCC/X11 | `g++ -std=c++17 -O2 main.cpp -o app -lX11 -ldl` |
| GCC/Wayland | `g++ -std=c++17 -O2 -DAINO_WAYLAND main.cpp -o app -ldl -pthread` |
| Clang/macOS | `clang++ -std=c++17 -O2 main.cpp -o app -framework Cocoa -framework CoreText -framework CoreGraphics -framework ImageIO` |

Windows 示例可用 `-DAINO_STATIC_EXE=ON` 静态链接编译器运行时，默认 OFF，仍使用系统 DLL。
`-static` 需要工具链提供完整静态运行时；CMake 不会静默回退。
仅当明确接受 DLL 部署时使用 `AINO_STATIC_EXE=OFF`；MinGW 此时采用
`-static-libgcc -static-libstdc++`，并随附工具链提供的 `libwinpthread-1.dll`。

Linux 文字后端运行时加载 FreeType/fontconfig，无需链接其开发库；X11 缺失时回退到 XFontSet，
原生 Wayland 缺失时建窗失败并报告原因。X11 缩放同步按需运行时加载 libXext，
缺失时窗口照常缩放，只是合成器不会在缩放期间保持上一帧。
中文还需安装 CJK 字体。Debian/Ubuntu 可安装：

```sh
sudo apt install libfreetype6 libfontconfig1 fonts-noto-cjk
```

`AINO_X11_TRACE=1 ./app` 可查看字体加载与兜底信息。

X11（包括 Wayland 会话中的 XWayland）默认从 XSETTINGS 的 `Xft/DPI`、
`Gdk/WindowScalingFactor` 以及 X resources 的 `Xft.dpi` 读取桌面缩放，设置变化后更新。
可用 `AINO_SCALE=1.5 ./app` 显式指定倍率；优先级高于 `GDK_SCALE` 和桌面设置，
有效范围为 0.5–4。桌面 DPI 与整数倍率不会重复相乘，`GDK_DPI_SCALE` 不用于整窗缩放。
`cfg.high_dpi=false` 时 X11 固定使用 1 倍，忽略上述设置。
窗口大小、尺寸约束、`set_size()` 和输入坐标统一使用逻辑像素。
上述缩放配置只适用于 X11/XWayland，不提供逐显示器的独立缩放。
原生 Wayland 使用 output / fractional-scale 协议，见 [Wayland 缩放说明](15-wayland.md)。

## 4. 最小程序

```cpp
#define AINO_IMPLEMENTATION
#include "aino.hpp"
#include <string>

int main() {
    aino::Window win(aino::WindowConfig{880, 560, "aino 示例"});
    if (!win.ok()) return 1;
    std::string email;
    bool notify = true;
    win.run([&](aino::Ui& ui) {
        ui.clear(ui.theme().window_bg);
        const aino::Rect panel(24, 24, 400, 220);
        ui.panel(panel);
        auto col = ui.vbox(panel, 10, 18);
        ui.heading("设置", col.next(30));
        ui.input(&email, col.next(24), aino::Style().hint("you@example.com"));
        ui.checkbox(&notify, "邮件通知", col.next(20));
        if (ui.button("保存", col.next(24))) win.set_title("设置已保存");
    });
    return 0;
}
```

## 5. 窗口与主循环

`win.run(frame_cb)` 处理事件、建立帧、调用绘制回调并上屏；无事件和动画时阻塞等待。
Windows 等待内核事件与线程消息，X11/Wayland 同时等待原生连接和唤醒描述符，Cocoa 使用主线程 RunLoop。
帧回调内不提供通用重绘请求。控件状态变化由当前输入帧处理；帧回调外的一次更新可调用
`ui.request_next_frame()`。自定义动画在需要推进时调用 `ui.request_animation_frame()`，
只续一帧；全局连续动画使用 `ui.set_animating(true)`，动画结束时必须关闭。
`ui.request_next_frame()` 在帧回调期间返回 `false`，避免回调无条件续帧。
`cfg.anim_fps` 可在创建时设置帧率上限；默认 `0` 跟随显示器刷新率，非零有限值
钳制到 1–240，并同时设置指针移动反馈上限；非有限值会输出诊断并被忽略。
运行时可调用 `win.set_anim_fps()`，
再用 `win.set_move_fps()` 单独调整指针移动反馈。它们只影响 `run()` 的按需调度，
不会启动持续绘制，也不限制手动 `render()`。

```cpp
aino::WindowConfig cfg;
cfg.width = 1120; cfg.height = 720;
cfg.min_width = 900; cfg.min_height = 600;
cfg.title = "aino";
cfg.resizable = true;
cfg.center = true;
cfg.high_dpi = true;
cfg.anim_fps = 30; // 默认 0：跟随显示器刷新率
aino::Window win(cfg);
win.set_title("新标题");
win.set_size(1280, 800);
```

`cfg.icon_path`：Windows 读取 `.ico`；macOS 设置应用图标；X11 设置 `_NET_WM_ICON`。
Wayland 使用 `cfg.app_id` 匹配已安装的 `.desktop` 图标，具体安装方式见 [15](15-wayland.md)。
Windows 大小图标按窗口 DPI 加载，跨显示器缩放变化时重载；自定义 ICO 建议包含
16、20、24、32、40、48、64、96、128、256 像素图层，避免用单一尺寸放大。
仓库示例的内嵌图标由 `assets/aino_icon.rc` 提供，修改图标后需要重新构建 exe。
`cfg.font_path`：Windows/macOS 可注册字体文件；Linux 按字体家族与 fontconfig 查找。
`font_family_mono` 用于等宽文本通道。`min_*` / `max_*` 均为逻辑尺寸。
`win.close()` 请求关闭，后台线程更新后调用 `win.wake()` 唤醒循环；跨线程共享应用状态仍需同步。
`wake()` 和 `close()` 只操作原子标志及本地通知资源，不调用 Xlib，可从后台线程调用。
其它 Window/Ui 操作在所属 UI 线程进行；Cocoa 必须使用主线程。多个线程各自调用 Xlib 时，
宿主仍需在任何 Xlib 调用前初始化 `XInitThreads()`。Gallery 子窗口使用同一个 UI 线程。

常规应用使用 `run` 管理帧生命周期；不要在帧回调里阻塞等待或执行网络操作。

## 6. 主题与强调色

```cpp
aino::Theme t = aino::Theme::dark();
t.set_tint(t.purple);
win.set_theme(t);
```

用 `set_tint()` 同步 `tint`、前景、焦点环和选中行颜色。
只改 `primary` 不能更新所有控件。切换浅深色时，从新主题工厂创建主题，再应用保存的强调色选择。
`set_theme()` 比较所有主题字段，值相同不会持续请求重绘。
全部字段与尺寸见 [02](02-style-and-theme.md)。

## 7. 常见问题

| 现象 | 检查 |
|---|---|
| 中文乱码 | 源码保存 UTF-8，MSVC 加 `/utf-8` |
| 链接重复定义 | 只在一个编译单元定义实现宏 |
| 缺少实现 | 实现宏必须在首次包含头文件前定义 |
| 图标按钮被拉长 | 传入正方形 `Rect`；按钮不自动改变布局宽高 |
| 滚动时状态变化 | 使用库滚动作用域，让组件 ID 按内容坐标生成；自定义动画使用稳定 ID |
| 空闲持续绘制 | 检查显式动画帧请求、`set_animating(true)`、聚焦光标、spinner 与应用计时器 |
| 文字被截断 | 用 `text_height()` 分配高度，绘制和测量使用相同 Style |

### CMake 集成和多窗口

可直接复制 `aino.hpp`，也可 `add_subdirectory(aino)` 后链接 `aino::aino`。
`cmake --install build --prefix <安装目录>` 提供 `find_package(aino CONFIG REQUIRED)`；
目标传递 C++17、线程及系统链接库，MSVC 同时传递 `/utf-8`。
调用方仍需在一个编译单元中定义 `AINO_IMPLEMENTATION`。

同线程的子窗口使用 `child.set_frame_callback(callback)` 注册，由主窗口 `run()` 一起调度。
窗口各自按需重绘，关闭子窗口不会结束主窗口。回调按值持有；避免捕获拥有该窗口的强引用形成循环。
窗口及状态应在所属 UI 线程销毁，不能在自己的帧或剪贴板完成回调内销毁自身；可先关闭，待回调返回后销毁。macOS 必须使用主线程。
跨线程业务更新调用 `wake()`，业务线程必须在窗口析构前退出。
`try_set_clipboard()` 返回系统写入结果，失败时剪切保留原文。
帧内读取使用 `request_clipboard(callback)`：完成回调在窗口线程执行；每个窗口最多一个请求，
新请求使前一个请求以空串完成，窗口析构取消尚未完成的回调。X11/Wayland 最多等待 2 秒、32 MiB，
不会在帧内同步等待数据；Windows/macOS 可能立即完成。失败和空内容都返回空串。
编辑器仅在目标、内容和选区仍匹配时应用结果；`clipboard()` 是显式同步查询，可能等待，应避免在交互帧调用。
`Ui::request_frame_in(seconds)` 在当前帧登记下次重绘，适合提示到期；持续需要时每帧重新登记。
