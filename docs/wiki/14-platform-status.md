# 平台能力与验收边界

本文说明当前源码能力与平台使用边界。历史验证见[平台记录](../reviews/platform-validation.md)，构建命令见[快速开始](01-quickstart.md)。

## 当前能力矩阵

表中的验证结论来自历史记录。“待原生验证”表示已有代码路径，仍需在目标环境复核交互。
Windows 离屏夹具直接构造输入，不能替代系统输入法、剪贴板和辅助技术的端到端检查。

| 能力 | Windows / Win32 | Linux / X11 | macOS / Cocoa | Android / NativeActivity |
| --- | --- | --- | --- | --- |
| CPU 绘制、文字及上屏 | DirectWrite 文字、GDI 回退，已有实窗和离屏像素检查 | 已有 X11、FreeType/fontconfig 和 XFontSet 路径；待原生验证 | 已有 CoreText/CoreGraphics 路径；缓存图像复用待原生验证 | `ANativeWindow` 直写、AFontMatcher+FreeType 文字；OPPO 真机已验证 |
| 后台唤醒和程序关闭 | 内核事件；实窗检查已有历史记录 | 非阻塞管道与 X 连接联合等待；待原生验证 | CFFileDescriptor 接主 RunLoop；待原生验证 | 唤醒管道注册到 ALooper；真机已验证 |
| 光标闪烁 | 按下一截止时间等待；实窗检查已有历史记录 | 同一截止时间接入等待；待原生验证 | 按截止时间与 RunLoop deadline 等待；待原生验证 | 同一截止时间接入等待；真机已验证 |
| 多窗口与原生关闭 | 同线程事件泵；Gallery 创建、取消、回填已实窗检查 | 同线程回调与关闭已实现；待原生验证 | 主线程回调、原生关闭与资源释放已实现；待原生验证 | 单窗，模板通过 `configChanges` 处理转屏等配置变化，真机已验证 |
| 剪贴板 | Unicode 系统读写与成功返回已实现；跨应用另验 | TARGETS/UTF8/TEXT、SelectionRequest 与 INCR 已实现；待原生互通验证 | NSPasteboard UTF-8 读写已实现；待原生互通验证 | 未接（需 JNI ClipboardManager）|
| 键盘和编辑 | 选区、快捷键和历史隔离已有探针；系统输入另验 | 键值、修饰键和 XIM 路径存在；待原生输入法验证 | 控制键、修饰键、Unicode、IME client 已实现；surrounding text 能力仍有限，待原生验证 | 软键盘经 Java InputConnection 桥；中文拼音组字提交已验证；无组字串预览 |
| 调整窗口、DPI 和失焦 | 已有事件与缓存更新路径；真实多显示器另验 | 尺寸变化后立即出帧、窗口背景跟随页面底色并应答 `_NET_WM_SYNC_REQUEST`；XSettings 和 XIM 焦点已实现；待桌面验证 | backing scale、尺寸、失焦和 Retina 缓冲已实现；待原生验证 | 密度取自 AConfiguration；缓冲随窗口尺寸重分配；转屏保留 UI 状态，真机已验证 |
| 通用键盘焦点 | Tab/Shift-Tab、Enter/Space 激活、菜单导航；slider/分割器方向键及 Home/End 已实现 | 共享控件逻辑；X11 首按/重复计数分别记录，待原生验证 | 共享控件逻辑和原生键盘映射已实现，待原生验证 | 共享控件逻辑；触摸已映射为指针输入，外接键盘待设备验证 |
| 系统无障碍桥接 | 尚未实现 UIA；焦点表不等于语义树 | 尚未实现 AT-SPI | 尚未实现 macOS Accessibility | 尚未实现 Android 无障碍桥接 |

源码核对入口为 `aino.hpp` 的 `win_proc`、`Window::poll/run`、`x11_handle`、
各平台 `Window::try_set_clipboard/request_clipboard` 及 `cocoa_*` 回调。
画廊素材子窗口入口为 `examples/gallery.cpp` 的 `open_material_window()`。
上述缺口不会因示例能编译或绘图像素通过而自动消失。

## 刷新率与空闲等待

默认的动画与悬停重绘目标跟随显示器。Windows 查询当前显示模式，X11 动态加载
`libXrandr.so.2` 查询刷新率，Wayland 取窗口所在输出的最高刷新率，macOS 读取
`NSScreen.maximumFramesPerSecond`。Android 在窗口变化和恢复时查询 Display，
API 30+ 还接收 Choreographer 的刷新率通知。初始回退值为 60 Hz。

`set_anim_fps()` 同时设置动画与悬停目标。如需不同的悬停频率，再调用 `set_move_fps()`。
实际呈现速度还受绘制耗时和系统调度影响，静止且没有定时任务时会阻塞等待事件。

## Linux / X11 缩放

X11 窗口改变尺寸时，服务器先用窗口背景像素补画面，之后才轮到应用重画。后端把窗口背景
同步为页面 `clear()` 的颜色（本帧没有调用时跟随主题底色），处理完尺寸变化就跳过出帧预算立即
重画，并应答 EWMH 的 `_NET_WM_SYNC_REQUEST`：支持该协议的窗口管理器（如 Mutter）在交互缩放
期间保持上一帧，等新尺寸的帧提交后再切换。计数器来自运行时加载的 `libXext.so.6`，不需要
开发包；加载不到时不声明该协议，窗口照常缩放，只是没有保持上一帧的效果。
`XFlush` 会把已到达的事件读进 Xlib 内部队列，主循环阻塞前会先检查这个队列，一帧进行中
到达的事件不会等到下一个事件到来才被处理。对应回归断言是 CTest 的 `resize_flash`。

## Android / NativeActivity

aino 的 NativeActivity 后端要求 Android 10（API 29）及以上。事件桥在 `aino.hpp` 内，无需编译 NDK 的
`native_app_glue.c`。构建脚本下载并校验 FreeType 源码包。
使用软键盘时请同步更新 `aino.hpp` 和提供 `InputConnection` 的 `AinoImeView.java`。
API 30+ 通过键盘高度回调平移画面，保持原布局。详见 [Android 接入](16-android.md)。

真机验证（OPPO PJE110 / Android 16 / arm64-v8a）：渲染与中文文字、触摸与拖动滚动、
开关滑块分段按钮交互、软键盘唤出与中文输入、键盘遮挡时输入框上移、
转屏保留状态、静置 CPU 0.0%。剪贴板、图像解码、颜色 emoji、惯性滚动尚未实现。

## Linux / 原生 Wayland

使用 `-DAINO_WAYLAND=ON`，不链接 X11、不依赖 XWayland；接入方法见
[原生 Wayland](15-wayland.md)。默认 Linux 构建仍为 X11。

| 能力 | 实现与边界 |
| --- | --- |
| 绘制与呈现 | FreeType/fontconfig 客户端文字、CPU 光栅器、wl_shm；最多三个缓冲，release 后复用 |
| 调度与多窗口 | 独立窗口连接、联合等待 socket/唤醒管道/剪贴板发送、frame callback 与按键重复截止时间 |
| 窗口管理 | xdg-shell 标题、尺寸约束与关闭；优先服务端装饰，缺少时使用库内标题栏；位置由 compositor 决定 |
| DPI | output 整数缩放；fractional-scale-v1 + viewporter 存在时采用首选分数缩放；混合 DPI 实屏另验 |
| 键盘与指针 | xkb keymap、Compose、修饰键快照、按键重复、按钮、双击、拖动、垂直滚动与主题光标 |
| 输入法 | 可选 text-input-v3，光标矩形、用途、预编辑与提交；未实现 surrounding-text、上下文删除和预编辑选区 |
| 剪贴板 | wl_data_device UTF-8，2 秒截止时间、32 MiB 上限、非阻塞发送；写入须有焦点和有效 serial |
| 桌面集成 | `WindowConfig::app_id` 匹配 .desktop。尚无公开拖放 API、触屏与无障碍桥接 |

源码入口是 `WaylandState`、`wayland_registry/create/present/dispatch` 与 Wayland 的 `Window` 方法。
协议表内嵌于头文件，系统库动态加载；普通构建不需要协议生成工具或第三方开发头文件。
日常 CI 编译示例和使用已安装 CMake 包的独立项目，发布验收在无头 Weston 运行选定探针。
各桌面环境和系统输入法的互通仍需实机验证。
