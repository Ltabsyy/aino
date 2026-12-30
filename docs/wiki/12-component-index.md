# 12 · 组件与示例索引

当前库使用 macOS 风格语义色与控件外观。尺寸、颜色和交互以当前 API 文档与
`aino.hpp` 为准；[社区设计资料](../macos27/README.md) 只作参考。背景材质使用模糊近似。

## 公开组件

| 用途 | API | 文档 |
|---|---|---|
| 文本 | `label`、`heading`、`subheading`、`muted_text`、`code_text`、`code_block` | [04 文本](04-text.md) |
| 容器与状态 | `panel`、`card`、`separator`、`badge`、`progress`、`progress_ring`、`skeleton` | [05 容器](05-containers.md) |
| 按钮与导航 | `button`、`icon_button`、`nav_item`、`toggle_button`、`button_group` | [06 交互](06-interactive.md) |
| 文本输入 | `input`、`search_field`、`textarea`、`input_group`、`input_otp`、`field` | [06 交互](06-interactive.md) |
| 选择与数值 | `checkbox`、`toggle`、`slider`、`tabs`、`segmented`、`select`、`radio_group`、`stepper`、`rating`、`toggle_group`、`toggle_group_multi`、`combobox`、`calendar`、`color_well`、`color_picker` | [06 交互](06-interactive.md) |
| 展示与条目 | `avatar`、`spinner`、`alert`、`breadcrumb`、`kbd`、`accordion`、`table`、`sparkline`、`bars`、`item`、`empty_state`、`pagination`、`image_well` | [07 展示](07-display.md) |
| 浮层 | `tooltip`、`menu`、`dialog`、`sheet`、`toast`、`popover`、`hover_card`、`alert_dialog`、`drawer`、`context_menu`、`menubar` | [08 浮层](08-overlays.md) |
| 布局 | `vbox`、`hbox`、`scroll`、`scroll_offset`、`scroll_to_index`、`scroll_visible`、`scroll_bar`、`split_pane`、`begin_measure`、`end_measure` | [03 布局](03-layout.md) |
| 绘图与材质 | `fill_polygon` 等几何图元、渐变、阴影、裁剪、文字度量、`draw_image`、`aspect_rect`、`system_icon`、`backdrop_blur`、`glass`、`GlassPanel` | [09 图元](09-primitives.md) |
| 动画与变换 | `tween`、`tween_color`、`fade`、`smooth`、`push_transform`、`pop_transform` | [11 动画](11-motion.md) |
| 按需重绘 | `request_animation_frame`、`request_frame_in`、`request_next_frame`、`Window::wake` | [11 动画](11-motion.md) |
| 控件状态 | `state_scope`、`release_state_scope` | [10 性能](10-performance.md) |

`card()` 是 `panel()` 的语义别名。`toggle()` 是开关，`toggle_button()` 是保留按下态的按钮。
`button_group()` 表示动作组；单选组使用 `toggle_group()`，多选组使用 `toggle_group_multi()`。
`menu()` 返回动作选择，`select()` 保存当前选中项，`combobox()` 另支持搜索。

## 可运行的示例

| 源码 | 适合查看的内容 |
|---|---|
| [counter.cpp](../../examples/counter.cpp) | 浅色卡片，纵向布局和等宽的 `+1`、`Reset` 按钮 |
| [sidebar_demo.cpp](../../examples/sidebar_demo.cpp) | 侧栏导航、设置分组与主题切换 |
| [gallery.cpp](../../examples/gallery.cpp) | 控件用法、组合示例和响应式布局 |
| [function_viewer.cpp](../../examples/function_viewer.cpp) | 自绘坐标轴、曲线与交互 |
| [mobile_gallery.cpp](../../android/mobile_gallery.cpp) | Android 触摸操作和移动端布局 |

桌面示例构建见 [快速开始](01-quickstart.md)，移动端见 [Android 接入](16-android.md)。

## Gallery 中的组合示例

`examples/gallery.cpp` 包含 17 个分类、48 张卡片。卡片数量与公开 API 数量不同：
同一张卡片可以演示多个 API，一些卡片由基础组件与图元组合而成。

| 示例 | 实现边界 |
|---|---|
| 搜索、密码与输入状态 | 复用输入组件，应用管理文本、校验状态及可见性 |
| 日期与时间 | `calendar` 配合应用持有的时间值；没有独立 DatePicker 对象 |
| 强调色池 | `color_well` 提供点击事件，应用调用 `Theme::set_tint()` 并保存色板选择 |
| 通知 | `toast` 配合应用持有的消息与关闭状态；画廊不自动倒计时 |
| 排序表格 | 应用排序数据，再绘制表格；`table` 本身不排序 |
| 轮播与分页 | 应用持有当前索引，用按钮与分页器切换内容，没有隐式自动播放 |
| 磨砂面板 | `GlassPanel` 配合应用限制拖动范围，滑块调整模糊、材质浓度与圆角 |
| Markdown 卡片 | 展示应用组织的文本内容，核心库不含 Markdown 解析器 |
| 工具栏、侧栏 | 由按钮、导航条目、布局器与系统图标组合 |
| 虚拟列表 | 滚动容器配合可见区计算，只绘制可见行 |
| 新建素材子窗口 | 在同一 UI 线程创建窗口，通过 `set_frame_callback` 登记绘制回调，由主窗口的 `run` 驱动并收集结果 |

公开 API 未出现在 Gallery 中不代表废弃。完整参数和限制见对应章节，
不要用卡片文案推断库已提供解析器、文件拖放、系统颜色选择器等能力。

## 使用范围

- 强调色使用 `Theme::set_tint()`，布局使用 `Stack` 和滚动作用域。
- 系统图标使用 `SystemIcon`；自定义 UTF-8 图标字符依赖应用选择的字体。
- `drawer` 的面板位置由 `box` 指定，没有隐式滑入动画。
- `image_well` 是展示占位，`color_well` 只报告点击；文件选择、拖放与系统颜色面板由应用接入。
- Linux/macOS 后端的已知限制见 [平台支持](14-platform-status.md)。

## 发布检查与性能采样

日常修改只编译受影响的目标，按需查看界面。发布时的回归检查与单独发起的性能采样见
[工具说明](../../tools/README.md)。

| 入口 | 用途 |
|---|---|
| `tools/regress.py --only <名称>` | 定向运行组件、布局、编辑、浮层等断言；`--list` 查看名称 |
| `tools/probe/docs_smoke.cpp` | 编译文档涉及的 API 用法 |
| `tools/probe/gallery_layout_probe.cpp` | 跨平台测量画廊卡片，检查越界与重叠，并验证 CI 布局报告格式 |
| `tools/perf_gallery.py` | 实际画廊静置、移动、滚动、拖动与悬停的 CPU 采样 |
| `tools/perf_bench.py` | 单组件静置、连续绘制与交互耗时对比 |
| `tools/shot_pages.py` | 更新按分类截图，需人工检查文字和布局 |
| `tools/child_window.py` | Windows 素材子窗口的创建、取消与回填 |

IME、字体与光栅基准等专项工具保留在 `tools/probe/`，
其中真实键盘和输入法检查需要人工运行，不放入默认回归。
