# 创建 Android 应用

Android 10（API 29）及以上使用 NativeActivity。复制 `aino.hpp` 和同级的 `android/` 即可。
在两者的父目录运行 `python android/build_apk.py`，会编译目录内的 `mobile_gallery.cpp`，
生成 `android/build/aino-gallery.apk`。复制源码时可忽略自动生成的 `android/build/`。

也可以直接生成自己的项目，生成后不需要保留画廊源码。

```sh
python android/create_project.py ../MyApp --package com.example.myapp --name "我的应用"
cd ../MyApp
python android/build_apk.py --doctor
python android/build_apk.py --launch
```

创建项目不需要 SDK，也不会覆盖已有目录。生成的项目可独立分发：

```text
MyApp/
├── aino.hpp
├── main.cpp
├── android/
│   ├── project.json
│   ├── build_apk.py
│   ├── CMakeLists.txt
│   └── app/
└── README.md
```

编辑 `main.cpp` 即可写界面和业务；名称、应用 ID、版本、APK 文件名和源码列表只需
修改 `android/project.json`。Java 键盘桥不需要改包名。权限和图标分别在
`android/app/AndroidManifest.xml` 与 `android/app/res/` 中配置。

构建需要 Python 3.10+、JDK 17+，以及 SDK Platform 35、Build-Tools、NDK 26+、CMake 3.22+ 和 Ninja。
Android Studio 的 SDK Manager 可安装 Android 组件。脚本会查找默认安装位置，
自定义 SDK / JDK 路径分别用 `ANDROID_HOME` / `JAVA_HOME`，特定 NDK 用 `ANDROID_NDK_HOME`。
FreeType 在首次构建时下载，不需要手动编译或安装运行库。

Android APK 包含 [FreeType](https://freetype.org/) 的字体渲染代码。分发 APK 时请保留以下致谢。

This software is based in part on the work of the FreeType Team.

只编译执行 `python android/build_apk.py`，默认构建 `arm64-v8a`，产物在 `android/build/`。
使用 `--install` 或 `--launch` 还需安装 SDK Platform-Tools（`adb`），
连接开启 USB 调试的设备或启动模拟器。x86_64 模拟器加 `--abi x86_64`。当前使用本机调试签名。

高级接入和功能边界见 [Android 接入](https://github.com/sudoevolve/aino/blob/main/docs/wiki/16-android.md)。

## 输入法桥版本匹配

`aino.hpp` 与 `AinoImeView.java` 必须一起更新。桥的 native 回调和
`attach/showIme/hideIme/detach` 都携带当前窗口的 `long generation`；
旧 Activity 的异步回调会被拒绝。删除通过 `imeDeleteSurrounding` 传递选区两侧的
实际长度，区分 UTF-16 单元和 Unicode 码点；提交与删除按到达顺序应用。
API 30+ 通过 `imeInsets` 回传键盘高度，画面随键盘平移，保持原布局。
API 29 可以输入文字，模板在该版本回传的键盘高度为 0，无法自动避让键盘。

## 帧缓存和可选性能日志

默认动画与交互目标跟随屏幕刷新率：API 30+ 接收 Choreographer 刷新率通知，API 29 在窗口配置或恢复时查询 Display，失败回退 60 Hz。显式 `set_anim_fps()` / `set_move_fps()` 优先；没有动画和输入时仍等待事件，不按屏幕频率空转。实际帧率取决于设备和页面负载。

在窗口回调开头调用 `ui.clear()` 后，库会比较绘制命令，按系统返回的实际脏区补画。
可复用的连续触摸滚动临时保存视口像素行，超过 16 MiB 的视口直接重绘，抬手后释放。
大编辑器按最多 72 行直接绘制到系统缓冲。键盘平移动画另存未平移的原图，
动画结束、暂停或窗口销毁时释放。静止输入不保留额外的整帧副本。

启动前通过 `adb shell setprop debug.aino.profile 1` 开启分段日志，重启应用后
使用 `adb logcat -s aino-perf:I` 读取。日志包含帧尺寸、完整／复用帧标志、总耗时、
锁缓冲、UI、缓存复制、提交和图片／模糊／填充／文字／阴影耗时，单位为微秒。
图元分项属于 UI 耗时，不应重复相加；这也不是系统实际呈现的 FPS。
完成定位后设置 `debug.aino.profile 0` 并重启应用。默认关闭，无需应用修改代码。
