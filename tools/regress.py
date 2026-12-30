"""发布验收入口：--full 先运行 CMake/CTest 核心，再补 Windows 实窗检查。"""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PROBE = os.path.join(HERE, "probe")
PY = sys.executable
results = []


def run(cmd, cwd=None, env=None, timeout=300):
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, encoding="utf-8",
                          errors="replace", timeout=timeout)


def step(name, ok, detail=""):
    skip = detail.startswith("SKIP:")
    results.append((name, True if skip else ok, detail))
    mark = "SKIP" if skip else ("OK  " if ok else "FAIL")
    print("[%s] %-34s %s" % (mark, name, detail))
    return ok


def release_core(build_dir, config, no_build):
    """CTest is the source of truth for core probe registration on every platform."""
    if no_build:
        cache = Path(build_dir) / "CMakeCache.txt"
        registered = Path(build_dir) / "CTestTestfile.cmake"
        if (not cache.is_file() or not registered.is_file()
                or not re.search(r"^AINO_BUILD_TESTS:BOOL=ON$", cache.read_text(encoding="utf-8"), re.M)):
            return False, "--no-build 需要已配置 AINO_BUILD_TESTS=ON 的候选构建目录"
    cmake = os.environ.get("AINO_CMAKE") or shutil.which("cmake")
    env = None
    if os.name == "nt":
        try:
            from msvc_build import CMAKE, msvc_env
            cmake = cmake or CMAKE
            if not no_build:
                env = msvc_env()
        except (SystemExit, OSError) as error:
            return False, str(error)
    if not cmake:
        return False, "找不到 CMake；可通过 AINO_CMAKE 指定"
    commands = []
    if not no_build:
        commands += [[cmake, "-S", ROOT, "-B", build_dir, "-DAINO_BUILD_TESTS=ON",
                      "-DAINO_BUILD_EXAMPLES=ON", "-DCMAKE_BUILD_TYPE=" + config],
                     [cmake, "--build", build_dir, "--config", config, "--parallel", "2"]]
    ctest_name = "ctest.exe" if os.name == "nt" else "ctest"
    ctest = str(Path(cmake).resolve().with_name(ctest_name))
    if not Path(ctest).is_file():
        ctest = shutil.which("ctest")
    if not ctest:
        return False, "找不到与 CMake 配套的 CTest"
    commands.append([ctest, "--test-dir", build_dir, "-C", config, "--output-on-failure", "--parallel", "2"])
    for command in commands:
        print("[release]", " ".join(command), flush=True)
        result = run(command, cwd=ROOT, env=env, timeout=1800)
        print(result.stdout)
        if result.returncode:
            return False, ((result.stdout or "") + (result.stderr or ""))[-2000:]
    return True, "CMake/CTest 核心发布验收完成"


def build_probe(name):
    source = Path(PROBE) / (name + ".cpp")
    exe = source.with_suffix(".exe")
    dependencies = {Path(HERE) / script for script in ("cl_one.py", "msvc_build.py", "toolchain.py")}
    pending = [source]
    while pending:
        path = pending.pop().resolve()
        if path in dependencies:
            continue
        dependencies.add(path)
        for include in re.findall(r'^\s*#\s*include\s*"([^"]+)"',
                                  path.read_text(encoding="utf-8-sig"), re.M):
            candidate = (path.parent / include).resolve()
            if candidate.is_file():
                pending.append(candidate)
    if exe.is_file() and exe.stat().st_mtime >= max(p.stat().st_mtime for p in dependencies):
        return True, "已是最新"
    r = run([PY, str(Path(HERE) / "cl_one.py"), str(source), str(exe),
             "/utf-8", "user32.lib", "gdi32.lib", "msimg32.lib", "imm32.lib"], cwd=PROBE)
    return r.returncode == 0, ((r.stdout or "") + (r.stderr or ""))[-400:]


def run_probe(name):
    exe = os.path.join(PROBE, name + ".exe")
    r = run([exe], cwd=PROBE)
    out = (r.stdout or "") + (r.stderr or "")
    # 探针返回码是稳定契约；断言条数只供展示，新增断言不应造成假失败。
    ok = r.returncode == 0
    tail = [l for l in out.strip().splitlines() if l.strip()][-1:] or [""]
    return ok, tail[0][:90]


def verify_gallery(extra=()):
    cmd = [PY, os.path.join(HERE, "verify_gallery.py")] + list(extra)
    r = run(cmd)
    out = (r.stdout or "") + (r.stderr or "")
    fails = [l.strip() for l in out.splitlines() if "[FAIL]" in l]
    if fails:
        return False, " | ".join(fails)[:160]
    line = [l for l in out.splitlines() if "共" in l and "失败" in l]
    return (r.returncode == 0), (line[0].strip() if line else out.strip()[-80:])


PROBES = (
    ('wake_probe', '后台通知：合并通知 / 并发交付'),
    ('window_wake_probe', '真实窗口：后台唤醒 / 关闭 / 光标定时 / 日志生命周期'),
    ('state_lifetime_probe', '控件状态生命周期：隐藏保留 / 显式释放 / 作用域隔离 / 延迟回调'),
    ('capture_probe', '鼠标捕获生命周期：控件消失 / 取消 / 失焦 / 正常拖动'),
    ('gallery_layout_probe', '画廊布局报告：跨平台测量 / 越界 / 重叠 / CI 格式'),
    ('example_ui_probe', '函数示例：侧栏裁剪 / 采样缓存 / 无效公式 / 输入快捷键'),
    ('macos_gallery_probe', 'macOS 主题联动 / 实际示例交互 / 响应式布局'),
    ('layoutprobe', 'Stack 布局计算'),
    ('newcomp_probe', '新增组件行为 + 像素'),
    ('raster_equiv', '光栅化 vs 参考实现'),
    ('shadow_text_probe', '阴影衰减 + 文本换行/裁剪/量高'),
    ('arc_probe', '圆弧无接缝 + 渐变 + 端帽'),
    ('polygon_probe', '多边形填充：凹角 / 平移 / 裁剪 / 无效顶点'),
    ('hover_anim_probe', 'spinner/skeleton 只悬停才动'),
    ('ime_probe', 'IME 组合窗/候选窗定位'),
    ('bigfeat_probe', '折行缓存/滚动/撤销/补间/变换'),
    ('edit_probe', '编辑器按键链路（撤销/重做/选区）'),
    ('resize_probe', '缩放后缓冲一致（无黑帧/无拉伸）'),
    ('overlay_probe', '浮层不穿透（点击/hover/光标/滚轮/键盘/层级）'),
    ('gate_order_probe', '浮层层级：后画的控件不得穿透弹层'),
    ('clip_probe', '剪贴板 C/X/V（不崩 + 复制/剪切/粘贴语义）'),
    ('scrollbar_probe', '滚动条拖动/点轨道（不再是纯装饰）'),
    ('ime_comp_probe', 'IME 组字串画进输入框（不是只在组合窗）'),
    ('widget_probe', '0.3.x 新控件行为（Toggle/OTP/Combobox/分页/月历/浮层/分割/菜单栏）'),
    ('interaction_probe', '存量控件交互（含稳定身份 / 撤销隔离 / 光标调度）'),
    ('measure_probe', '测量模式不落像素 + 嵌套滚动归属'),
    ('click_probe', '点击归属（裁剪外不吃点击 / 一次按下只归一个）'),
    ('cfg_probe', 'WindowConfig（字体名/尺寸约束/居中/可缩放）'),
    ('hover_fade_probe', 'hover 淡入淡出无暗闪（透明底只推 alpha）'),
)

CORE = {"state_lifetime_probe", "wake_probe", "window_wake_probe", "capture_probe", "macos_gallery_probe", "interaction_probe", "widget_probe", "overlay_probe",
        "click_probe", "scrollbar_probe", "hover_fade_probe"}
# Only checks not already registered in CTest belong here. Core registration stays in CMake.
WINDOWS_EXTRAS = {"hover_anim_probe", "ime_probe", "resize_probe", "ime_comp_probe"}


def child_window_probe():
    r = run([PY, str(Path(HERE) / "child_window.py")], timeout=90)
    out = ((r.stdout or "") + (r.stderr or "")).strip()
    return r.returncode == 0, out.splitlines()[-1] if out else "无输出"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    group = ap.add_mutually_exclusive_group()
    group.add_argument("--full", action="store_true", help="CTest 核心发布验收及 Windows 补充检查")
    group.add_argument("--only", help="逗号分隔的探针名称")
    ap.add_argument("--no-build", action="store_true", help="直接使用已有产物")
    ap.add_argument("--list", action="store_true", help="列出可选探针")
    ap.add_argument("--build-dir", default=str(Path(ROOT) / "build" / "release-check"))
    ap.add_argument("--config", default="Release")
    args = ap.parse_args()
    results.clear()
    if args.list:
        for name, label in PROBES:
            print(name + ": " + label)
        return 0
    if args.full:
        ok, detail = release_core(os.path.abspath(args.build_dir), args.config, args.no_build)
        step("核心发布验收", ok, detail)
        if not ok:
            return 1
        if os.name != "nt":
            print("Windows 实窗补充检查不适用于此平台；核心检查由 CTest 完成。")
            return 0
    wanted = set(args.only.split(",")) if args.only else (WINDOWS_EXTRAS if args.full else CORE)
    unknown = wanted - {n for n, _ in PROBES}
    if unknown:
        ap.error("未知探针: " + ", ".join(sorted(unknown)))
    selected = [p for p in PROBES if p[0] in wanted]
    if args.full:
        gallery = next((path for path in (
            Path(args.build_dir) / args.config / "aino_gallery.exe",
            Path(args.build_dir) / "aino_gallery.exe") if path.is_file()), None)
        if gallery is None:
            step("发布画廊产物", False, "指定构建目录中没有 aino_gallery.exe")
            return 1
        # Both desktop scripts must inspect the exact CMake build validated above.
        os.environ["AINO_GALLERY_EXE"] = str(gallery.resolve())
    for name, label in selected:
        if not args.no_build:
            ok, detail = build_probe(name)
            if not ok:
                step("编译 " + name, False, detail)
                continue
        ok, detail = run_probe(name)
        step(label, ok, detail)
    if args.full:
        for name, check in (("画廊实窗", verify_gallery),
                            ("子窗口", child_window_probe)):
            ok, detail = check()
            step(name, ok, detail)
    failures = sum(not ok for _, ok, _ in results)
    print("\n共 %d 项，失败 %d 项" % (len(results), failures))
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main())
