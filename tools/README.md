# 开发与验证工具

核心库和普通示例不依赖 Python。优先使用仓库根目录的 CMake 构建；
工具脚本按用途运行，避免将所有历史排障程序视为同一种测试。

核心回归的统一入口为 `-DAINO_BUILD_TESTS=ON` 和 CTest，用法见 `docs/wiki/01-quickstart.md`。
日常仅编译受影响目标；自动断言、回归和性能采样在发布验收时运行。
`python tools/regress.py --full` 先配置、构建并运行完整 CTest 核心，再在 Windows 补充
IME、窗口配置与画廊实窗检查；`--build-dir` / `--config` 指定候选产物，
`--no-build` 使用该目录已有的测试和示例。Linux/macOS 完成 CTest 后退出，原生检查需要桌面环境。
多编译单元链接探针需由 CMake 同时编译实现与调用者，不能作为单文件用 `cl_one.py` 构建。

| 类别 | 入口 | 说明 |
| --- | --- | --- |
| 构建 | `build.py`、`cl_one.py`、`msvc_build.py`、`toolchain.py` | Windows 辅助入口；需自行安装编译器；`AINO_GXX` 可显式指定 g++ |
| Wayland 协议 | `generate_wayland_protocols.py` | 从系统 XML 更新头文件内 ABI 与许可；只在升级协议时运行，普通构建不需要 |
| 功能回归 | `regress.py --full`、CTest | CTest 是核心注册来源；Python 追加 Windows 专项检查，两个实窗脚本使用同一候选画廊 |
| 布局/截图 | `verify_gallery.py`、`verify_render.py` | Windows 桌面及实际像素验证；不能用测量结果替代截图 |
| 性能 | `perf_stress.py`、`perf_gallery.py`、`perf_bench.py` | 成规模负载、CPU、工作集/私有内存和交互采样；测量口径见 `docs/wiki/10-performance.md` |
| 专项探针 | `probe/` | 自动断言、历史复现和字体/IME 诊断并存；GUI 探针需要相应桌面环境 |
| 合成等价性 | `probe/shadow_mask_probe.cpp`、`probe/icon_mask_probe.cpp` | 投影掩膜缓存（≤1 LSB）与图标整行合成（逐字节）的前后对照，已进 CTest |

Python 脚本建议使用 Python 3.10+。进程采样额外安装 `python -m pip install -r tools/requirements.txt`；
其它平台 API 由脚本按用途调用，不能据此假设脚本跨平台可运行。

新增或修改代码遵循根目录 `.editorconfig` 和 `.clang-format`；
格式化仅限实际修改的代码段，不执行全仓重排。UI 开发还须遵循根目录 `AGENTS.md`。
`build/` 下的探针输出、截图和日志均为本地产物；确认程序有无独立验证价值后再清理源码。

## 探针的三类归属

`probe/` 里的源码不都是同一种东西，改动前先确认属于哪一类：

1. **进 CTest 的自动断言**：由 `cmake/Tests.cmake` 的 `aino_add_test()` 注册（如 `state_lifetime`、
   `interaction`、`overlay`、`widget`、`raster_equiv`、`shadow_mask`、`icon_mask`、`resize_flash`）。
   发布验收必须保持全绿，日常改动只编译受影响夹具。
2. **性能台架**：`perf_comp.cpp`、`spin_probe.cpp`、`blur_bench.cpp`、`bench.cpp` 一类，
   手动运行、看数字，不做断言（时间阈值在 CI 上不可靠）。
3. **历史复现与手工诊断**：未注册的 `ime_*`、`font_*`、`twin_probe` 等
   共 20 余个，用来复现当时的具体现象（IME 闪烁、字体回退），
   **不参与构建、不进 CI**。它们的价值是"下次遇到同样的现象时有一份可跑的现场"，
   不是回归门禁；改动核心代码时不需要运行它们。

新增探针时请说明属于哪一类，并避免把第 3 类当成第 1 类来依赖。

## 成规模性能采样

`probe/perf_stress.cpp` 属于手动性能台架，不注册进 CTest。显式开展性能评估时运行，
普通开发不自动执行，也不将环境相关的耗时阈值作为功能断言。

```sh
python tools/cl_one.py tools/probe/perf_stress.cpp build/performance/perf_stress.exe
python tools/perf_stress.py --exe build/performance/perf_stress.exe --out build/performance
python tools/perf_stress.py --exe build/performance/perf_stress.exe --suite interaction --only list_virtual --counts 100000 --modes scroll --duration 60 --repeat 1
```

台架需要 Windows 交互桌面及 `psutil`，采样时串行占用可见窗口并移动真实指针，结束后恢复指针位置。
采样期间请避免操作其它窗口；遮挡或窗口不在桌面上会记为未测得。不要并行运行其它性能台架或编译任务。
支持 `--suite render|interaction|extended|all`、`--only`、`--counts`、`--modes`、`--duration`、`--repeat`。
`extended` 补充填充面积、长斜线、背景模糊、图像采样及按需生成列表文字；
`--header` 用于隔离实验时记录实际编译头文件的 SHA-256。

每次运行建立独立目录，保留逐工况 JSON、日志和总表 `results.json`。
目录使用微秒时间戳；同一工况输出或 `.start/.ready/.go` 握手文件已存在时会拒绝复用，
避免陈旧握手把预热帧混入采样。请保留失败现场并另开一轮，勿清理后覆盖原始记录。
默认三轮，逐轮轮换工况顺序，不取最快轮替代其余结果。同步渲染预热 20 帧，采样至少 3 秒且不少于 120 帧；
交互使用正常事件循环，预热后握手并默认采样 6 秒。`render` 的倒数不代表显示刷新率。
`draw` 只含绘制回调；`render` 包含帧开始/结束与同步上屏；`interval` 含调度等待。
交互起点强制的一帧计入 `frames`，因此静置 `frames=1` 表示起点后没有额外重绘。

CPU 同时给出单逻辑核与整机口径；内存每约 50 ms 采样工作集、私有提交、进程历史峰值、句柄、GDI/USER 对象。
`event_to_draw` 是最新投递标记到下一次绘制回调完成的时间，标记可合并，不能视作逐事件延迟或屏幕显示延迟。
拖动、点击、输入和滚动的实际变化随结果记录；`interaction_effective=false` 的数据不能用来证明交互性能。

官网/Wiki 使用 `python tools/build_site.py` 打包到 `build/site/`，只依赖 Python 标准库。
本地预览直接启动静态服务器，不使用回归工具；打包与 GitHub Pages 发布方法见 [网站说明](../site/README.md)。

滚动绘制的单工况性能采样使用 `tools/perf_scroll.cpp`，不接入 CTest。在 MSVC 开发者命令行中：

```bat
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /DNDEBUG /I. tools\perf_scroll.cpp /Fe:build\perf_scroll.exe user32.lib gdi32.lib ole32.lib windowscodecs.lib
build\perf_scroll.exe 2000 2400 virtual 44
build\perf_scroll.exe 2000 1800 virtual 37.375
```

参数依次为总行数、采样帧数、`virtual`（仅提交可见行；其他值提交全部行）、每帧逻辑位移。
可选第五个参数为标题说明的重复次数（0～64），用于比较较长文本的成本，默认 0。
工具预热 30 帧后输出进程 CPU 时间/帧、同步渲染时间/帧及填充、文字分项；吞吐量不代表屏幕实际呈现 FPS。

品牌资源使用 `python tools/build_icons.py` 从 `assets/aino_icon.svg` 内嵌原图生成 PNG 与多尺寸 ICO。
仅这个资源生成步骤需要 Pillow（`python -m pip install Pillow`），普通构建使用已提交资源。
PNG 与 ICO 使用一致的可见轮廓和留白；ICO 包含 16、20、24、32、40、48、64、96、128、256 像素图层。
Windows CMake 示例嵌入该 ICO；替换资源后需重新构建可执行文件。
