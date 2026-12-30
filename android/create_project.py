#!/usr/bin/env python3
"""生成只依赖本目录与 aino.hpp 的独立 Android 项目，不需要先安装 SDK。"""
import argparse
import json
import re
import shutil
import sys
from pathlib import Path

ANDROID = Path(__file__).resolve().parent
ROOT = ANDROID.parent


def main():
    parser = argparse.ArgumentParser(description="创建独立的 aino Android 项目（Python 3.10+）")
    parser.add_argument("directory", type=Path, help="新项目目录；已有目录不会被覆盖")
    parser.add_argument("--package", default="com.example.myapp", help="应用 ID，默认 com.example.myapp")
    parser.add_argument("--name", help="应用显示名称，默认使用目录名")
    args = parser.parse_args()
    destination = args.directory.expanduser().resolve()
    if destination.exists():
        parser.error(f"目录已存在，未写入任何文件：{destination}")
    if destination.is_relative_to(ANDROID):
        parser.error("项目目录不能放在模板的 android/ 内")
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)+", args.package):
        parser.error("--package 应为点分包名，例如 com.example.myapp")
    name = args.name if args.name is not None else destination.name
    if not name.strip() or any(ord(char) < 32 for char in name):
        parser.error("应用名称不能为空或包含控制字符")
    for path in (ROOT / "aino.hpp", ANDROID / "templates/main.cpp", ANDROID / "CMakeLists.txt",
                 ANDROID / "build_apk.py", ANDROID / "app/AndroidManifest.xml"):
        if not path.is_file():
            parser.error(f"模板文件缺失：{path}")

    destination.mkdir(parents=True)
    (destination / "android").mkdir()
    shutil.copy2(ROOT / "aino.hpp", destination / "aino.hpp")
    shutil.copy2(ANDROID / "templates/main.cpp", destination / "main.cpp")
    for filename in ("CMakeLists.txt", "build_apk.py"):
        shutil.copy2(ANDROID / filename, destination / "android" / filename)
    shutil.copytree(ANDROID / "app", destination / "android/app")
    config = {"name": name, "application_id": args.package, "version_name": "1.0.0",
              "version_code": 1, "sources": ["main.cpp"], "apk_name": args.package.split(".")[-1]}
    (destination / "android/project.json").write_text(json.dumps(config, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    (destination / ".gitignore").write_text("android/build/\n__pycache__/\n", encoding="utf-8")
    if (ROOT / "LICENSE").is_file():
        shutil.copy2(ROOT / "LICENSE", destination / "LICENSE")
    (destination / "README.md").write_text("""# aino Android 应用

先安装 Python 3.10+、JDK 17+，以及 Android SDK 的 Platform 35、Build-Tools、
NDK 26+、CMake 3.22+ 和 Ninja。Android Studio 的 SDK Manager 可安装 Android 组件。
脚本会查找默认 SDK 目录；自定义位置可设置 ANDROID_HOME 和 JAVA_HOME。

在项目根目录检查环境并构建 APK。

```sh
python android/build_apk.py --doctor
python android/build_apk.py
```

默认输出 arm64-v8a 调试签名包，位于 `android/build/`。安装 SDK Platform-Tools 并连接已开启 USB 调试的设备后，
执行 `python android/build_apk.py --launch` 可安装并启动。x86_64 模拟器还需加 `--abi x86_64`。

编辑 main.cpp 编写界面和业务。android/project.json 管理启动器中的应用名、
应用 ID、版本、APK 文件名以及源码列表；源码路径相对于项目根目录。
Java 键盘桥已有默认配置，无需随应用 ID 改包名。
可在 `android/app/AndroidManifest.xml` 中扩展权限，在 `android/app/res/` 中替换图标。

首次编译自动下载并静态链接 FreeType；离线时可将 AINO_FREETYPE_DIR 环境变量
设为已解压的 FreeType 源码目录。项目可独立移动，不依赖原 aino 仓库。

分发 APK 时请在随附文档中保留 FreeType 致谢。

This software is based in part on the work of the FreeType Team (https://freetype.org/).
""", encoding="utf-8")
    print(f"已创建：{destination}\n编辑 main.cpp 后执行：python android/build_apk.py --launch")


if __name__ == "__main__":
    try:
        main()
    except OSError as error:
        sys.exit(f"[aino] 创建项目失败：{error}")
