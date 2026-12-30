# 16 Android 接入

aino 的实验性 Android 后端支持 Android 10（API 29）及以上。它通过 **NativeActivity**
接收系统提供的窗口，直接把 CPU 像素写进 `ANativeWindow` 缓冲，无需 OpenGL/EGL。

---

## 一、接入需要什么

| 项目 | 说明 |
| --- | --- |
| `aino.hpp` | 唯一的库文件。Android 后端在头文件内（`AINO_PLATFORM_ANDROID`），**不需要**编译 NDK 的 `native_app_glue.c` |
| 本机工具链 | Python 3.10+、JDK 17+、Android SDK Platform 35、Build-Tools、NDK 26+、CMake 3.22+ 和 Ninja。安装或启动还需 Platform-Tools（`adb`） |
| FreeType | **唯一的构建期依赖**：Android 没有公开的字形光栅化 API，文字需要自己光栅化。`android/CMakeLists.txt` 在配置期下载官方 2.13.3 源码包并校验 SHA256；不入仓库 |
| Java 键盘桥 | 新项目默认携带并配置，无需自行编写或修改包名；不需要软键盘时可移除，见 §四 |

其余部分（`AndroidApp` 事件桥、生命周期、触摸映射）都在 `aino.hpp` 内。

### 目录

```
android/
├── create_project.py           初始化独立应用；无需 SDK
├── project.json                应用名称、包名、版本、源码列表
├── CMakeLists.txt              NDK 工程：编译应用 + 裁剪版 FreeType
├── build_apk.py                环境检查、构建、签名、安装和启动
├── templates/main.cpp          初始应用：输入框、按钮和外观切换
├── app/
│   ├── AndroidManifest.xml     NativeActivity 声明
│   ├── ftmodule_android.h      FreeType 模块注册表（裁剪版）
│   ├── ftoptions_android.h     FreeType 选项（关掉外部压缩库）
│   └── java/dev/aino/bridge/AinoImeView.java   固定内部包名，不随应用 ID 改动
└── mobile_gallery.cpp          移动端示例：桌面预览与 Android 共用源码
```

---

## 二、创建自己的项目

从 aino 仓库根目录执行，也可只保留 `aino.hpp` 和完整的 `android/` 目录后执行：

```sh
python android/create_project.py ../MyApp --package com.example.myapp --name "我的应用"
cd ../MyApp
python android/build_apk.py --doctor
python android/build_apk.py --launch
```

第一条命令不需要 SDK，且拒绝覆盖已有目录。生成的项目包含自己的 `aino.hpp`、
`main.cpp`、`android/`、README 与 `.gitignore`，不依赖画廊或原仓库路径。
编辑 `main.cpp` 即可写应用。只编译时不加 `--launch`；安装启动需要开启 USB 调试并连接设备。

`--doctor` 只检查配置和本机工具链，不下载依赖或编译。
脚本会发现常见的 Windows、macOS、Linux SDK 路径和 Android Studio 自带的 JDK；
自定义位置用 `ANDROID_HOME`、`JAVA_HOME`，指定 NDK 时用 `ANDROID_NDK_HOME`。
缺少组件时会给出安装提示。

`android/project.json` 是应用信息的入口：

```json
{
  "name": "我的应用",
  "application_id": "com.example.myapp",
  "version_name": "1.0.0",
  "version_code": 1,
  "sources": ["main.cpp"],
  "apk_name": "myapp"
}
```

`name` 是启动器中的应用名。`sources` 相对于项目根目录，可增加自己的 `.cpp`，
只在一个编译单元中定义 `AINO_IMPLEMENTATION`。可选的 `min_sdk` 和 `target_sdk` 分别默认
为 29 和 35。更改 `target_sdk` 时要安装对应的 SDK Platform。
修改应用 ID 后，Manifest 和安装启动命令会同步更新，Java 桥保持不变。
最终 APK 为 `android/build/myapp.apk`，使用本机调试签名。
图标位于 `android/app/res/`；权限等高级配置写在 Manifest 模板中。
项目移动到新位置后，可加 `--clean` 清除旧的构建缓存。

### 底层应用入口

生成的 `main.cpp` 已包含 Android 入口和软键盘配置。下面是只显示一行文字的精简写法。

```cpp
#define AINO_IMPLEMENTATION
#include "aino.hpp"

static void body(aino::detail::AndroidApp* app) {
    aino::WindowConfig cfg;
    cfg.native_surface = app->window;      // 窗口由系统给
    cfg.ime_java_class = "dev.aino.bridge.AinoImeView";
    aino::Window win(cfg);
    if (!win.ok()) return;
    win.run([](aino::Ui& ui) {
        ui.clear(ui.theme().window_bg);
        const aino::Rect view(0, 0, ui.width(), ui.height());
        auto column = ui.vbox(view, 0, 16);
        ui.label("Hello", column.next(24));
    });
}

AINO_ANDROID_MAIN(body)
```

manifest 里声明 NativeActivity，库的 `android.app.lib_name` 指向你的 .so：

```xml
<activity android:name="android.app.NativeActivity" android:exported="true"
          android:configChanges="orientation|screenSize|screenLayout|smallestScreenSize|keyboardHidden|keyboard|navigation|uiMode|density|fontScale">
    <meta-data android:name="android.app.lib_name" android:value="main"/>
    <intent-filter>
        <action android:name="android.intent.action.MAIN"/>
        <category android:name="android.intent.category.LAUNCHER"/>
    </intent-filter>
</activity>
```

`configChanges` 拦截转屏与配置变化：Activity 不重建，窗口只是 resize，
UI 状态（输入框内容、滚动位置）原地保留。系统字体与输入法的交互仍由框架处理。

---

## 三、窗口与渲染

- **分辨率**：默认按窗口的物理分辨率渲染（`WindowConfig::render_scale = 0`）。
  窗口尺寸变化时缓冲随之重分配，转屏、分屏、折叠屏展开都会跟随。
  显式设置的正数会限制在 0.25～1 之间。低于 1 时由 SurfaceFlinger 放大画面，
  逻辑布局不变，实际渲染分辨率下降。
- **DPI**：默认用 `AConfiguration` 的密度换算，160 dpi 对应 1 倍，缩放范围为 1～4 倍。
- **刷新率**：默认按显示器刷新率调度动画。API 30+ 接收 Choreographer 的刷新率通知，
  API 29 在窗口变化或恢复时查询 Display，查询失败回退至 60 Hz。
- **局部重绘**：在窗口帧回调开头调用 `ui.clear()` 后，库先比较绘制命令，再按
  `ANativeWindow_lock` 实际返回的区域重画。大编辑器可以按 72 行分段写入系统表面。
  连续拖动时临时缓存可复用的视口行，上限 16 MiB，抬手或暂停后释放。
- **事件等待**：生命周期、触摸、后台 `wake()` 与 JNI 输入都接入同一 looper。
  无待绘制内容或定时动画时阻塞等待事件，不做固定 16ms 轮询；暂停或 surface 收回期间停止绘制。
- **资源交接**：系统销毁窗口、输入队列的回调等待应用线程停止使用资源后才返回。
  Activity 销毁会等待应用线程退出；重新创建 Activity 使用新的上下文。
- **文字**由 `AFontMatcher` 按 Unicode 码点匹配字体，中日韩回退由系统配置决定。
  FreeType 将字形光栅化为灰度位图，位图缓存预算为 4 MiB。
- **系统图标**：Android 没有 SF Symbols / Segoe Fluent Icons，库用平台无关图元
  自绘常用符号的矢量掩膜。

---

## 四、软键盘（可选）

NativeActivity 的默认内容视图不提供 `InputConnection`。
直接调用 `ANativeActivity_showSoftInput` 在实测设备上会被系统拒绝。
模板用一个 1×1 的可聚焦 View 提供 `InputConnection`，在点击输入框时请求焦点。

新项目已携带 `android/app/java/dev/aino/bridge/AinoImeView.java`，其内部包名与
应用 ID 无关，`main.cpp` 默认配置：

```cpp
cfg.ime_java_class = "dev.aino.bridge.AinoImeView";
```

**升级时请同时更新 `aino.hpp` 和 `AinoImeView.java`。** Java 模板的 `attach`、`showIme`、
`hideIme`、`detach` 都接收 `(Activity activity, long generation)`。原生侧用
`RegisterNatives` 绑定以下四个回调。每个回调也带有 `generation`，旧窗口的异步事件会被丢弃。

| 回调 | 用途 |
| --- | --- |
| `imeCommitText` | 提交文字，包括拼音组字后的中文整串。JNI 将 UTF-16 转为标准 UTF-8 |
| `imeDeleteSurrounding` | 传递选区前后的删除长度，区分 UTF-16 单元与 Unicode 码点，和文字提交按到达顺序处理 |
| `imeKey` | 将编辑器完成操作作为回车键传递 |
| `imeInsets` | 报告键盘可见高度。API 30+ 支持随动画更新，API 29 的模板回传 0 |

API 30+ 键盘弹出时保留完整布局，光标被遮挡时才按系统报告的键盘高度平移画面。
平移动画期间复用未平移的内容，动画结束后释放缓存。API 29 不提供这项自动避让。

无需软键盘时可省略 `ime_java_class` 配置和 Java 桥文件。
嵌入已有 Android 工程时，也可自行选择 Java 包名，再同步配置该字段。

---

## 五、触摸

| 手势 | 行为 |
| --- | --- |
| 单指按下/抬起 | 鼠标左键（`pressed` / `released` 边沿） |
| 横向拖动 | 保持按压并跟手 —— 滑块、拖动条 |
| 纵向拖动 | 合成滚轮 —— 列表滚动；滚动手势一旦成立，抬手不会触发点击 |
| 第二根手指 | 转入滚动 |
| BACK | 键盘开着时先收键盘，否则交给系统退出 |

触摸按下、抬起和取消会立即请求绘制。连续移动累积位移，在下一帧统一处理，
避免高采样率触摸屏重复触发绘制。

惯性滚动（fling）与双指缩放尚未实现，见 [平台与功能边界](14-platform-status.md)。

---

## 六、构建

```sh
python3 android/build_apk.py            # 只构建
python3 android/build_apk.py --install  # 构建并 adb install -r
python3 android/build_apk.py --launch   # 构建、安装并启动
python3 android/build_apk.py --abi x86_64 --launch  # x86_64 模拟器
```

脚本默认构建 `arm64-v8a`，不依赖 Gradle。CMake 和 Ninja 用 NDK 编译原生代码，
`javac` 和 `d8` 编译 Java 桥，`aapt2` 处理资源，最后用 `zipalign` 和 `apksigner` 对齐、签名并验证。
调试签名用 `~/.android/debug.keystore`，没有则自动生成。

GitHub Actions 的 `Android / arm64 APK` 任务使用 NDK 26 构建 APK，并将产物上传为
`aino-android-arm64`，另构建独立的初始应用并上传 `aino-android-starter`。
API 29/35 的 x86_64 模拟器任务运行触摸、图标、IME 编辑和图片采样检查，
并检查画廊启动、空闲停帧、切后台恢复及转屏。高刷新率与性能仍需真机验证。

离线构建时，将 `AINO_FREETYPE_DIR` 指向已解压的 FreeType 源码目录。在 POSIX shell 下可这样执行。

```sh
AINO_FREETYPE_DIR=/path/to/freetype-2.13.3 python3 android/build_apk.py
```

更换下载源可设置 `AINO_FREETYPE_URL`，源码包仍按固定 SHA256 校验。

在原仓库根目录可构建移动画廊的桌面预览。预览目标使用 `android/mobile_gallery.cpp`，
由 `create_project.py` 生成的独立项目不含该示例。

```sh
cmake -S . -B build
cmake --build build --config Release --target aino_mobile_gallery
```

---

## 七、已知限制

| 项 | 状态 |
| --- | --- |
| 剪贴板 | 未接（需要 JNI + ClipboardManager） |
| 图像解码 | `Image::load` 在 Android 上不可用 |
| 彩色 emoji | 可以提交和保存文字，无法绘制彩色字形 |
| 惯性滚动 | 未实现（拖动即滚，无动量） |
| 组字串预览 | 只取 IME 的最终提交，拼音过程中不显示临时串 |
| 多点触控 | 单指 + 双指转滚动，无缩放 |

---

## 参见

- [Android 适配分析](../design/16-android-port.md) —— 方案取舍与实测记录
- [平台与功能边界](14-platform-status.md) —— 各后端支持范围
- [性能与资源](10-performance.md) —— 绘制与缓存预算
