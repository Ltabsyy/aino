# 02 · 样式与主题

当前主题采用 macOS 风格，颜色使用原生语义命名。
尺寸和颜色以 `aino.hpp` 的主题工厂为准；资料来源与映射见 [设计资料](../macos27/README.md)。
背景材质使用模糊近似，没有折射与色散。

`Style` 是每个组件的可选最后一个参数，`Theme` 是全局配色与度量。
本篇把两者的字段逐项列出，并给出每个字段的默认值与生效规则。

---

## 1. 基础类型

### 1.1 `Color`

```cpp
struct Color { uint8_t r, g, b, a; };
```

| 成员 | 说明 |
|---|---|
| `Color(r, g, b, a = 255)` | 直接构造，分量 0..255 |
| `Color::hex(0xRRGGBB, alpha = 255)` | 十六进制构造，`0x18181B` 这种写法 |
| `Color::rgba(r, g, b, a = 255)` | 同上，各分量独立给 |
| `Color::none()` | **未设置**（等价于 alpha=0），所有 `Style` 颜色字段的默认值 |
| `Color::white()` / `black()` / `transparent()` | 快捷构造 |

| 方法 | 说明 |
|---|---|
| `is_none()` | 判断是否「未设置」。**只看 `a == 0`，不检查 RGB** |
| `with_alpha(a)` | 换一个 alpha（0..255） |
| `scaled_alpha(f)` | 按倍率缩放当前 alpha（`0.55` = 压到 55%） |
| `alpha255(v)` | alpha 直接给 0..255，自动夹取 |
| `mix(other, t)` | 线性插值，`t=0` 返回自身，`t=1` 返回 `other`（含 alpha） |
| `lighten(amount)` | 每个通道朝 255 靠拢 `amount` 比例（0..1） |
| `darken(amount)` | 每个通道乘以 `1-amount` |
| `over(base)` | 将当前颜色按 alpha 合成到不透明底色，返回不透明结果 |
| `luminance()` | 感知亮度 0..1 = `(0.2126r + 0.7152g + 0.0722b)/255` |
| `rgb24()` | 打包成 `0xRRGGBB` |
| `==` / `!=` | 四通道全等 |

`Style` 中 alpha 为 0 的颜色表示未设置，不能用透明色覆盖组件默认背景。
图元的透明色则直接跳过绘制。`mix()` 同时插值 RGB 与 alpha；做淡入时使用
`accent.scaled_alpha(t)` 保持 RGB，避免从透明黑插值带来的暗色中间帧。

### 1.2 `Rect`

```cpp
struct Rect { float x, y, w, h; };
```

| 成员 | 说明 |
|---|---|
| `Rect(x, y, w, h)` | 左上角 + 宽高（逻辑单位） |
| `Rect::from_ltrb(l, t, r, b)` | 左上右下 |
| `Rect::centered(cx, cy, w, h)` | 由中心点构造 |
| `left()/top()/right()/bottom()` | 四条边坐标 |
| `cx()/cy()` | 中心点 |
| `empty()` | `w <= 0 || h <= 0` |
| `contains(x, y)` / `contains(Vec2)` | 点是否在内（**右/下边界不含**） |
| `intersects(other)` | 是否相交 |
| `inset(d)` / `inset(dx, dy)` | 向内收缩（负值等于 `expand`） |
| `offset(dx, dy)` / `offset(Vec2)` | 平移 |
| `expand(d)` / `outset(d)` | 向外扩张（= `inset(-d)`） |
| `cut_left(n)` | **切走**左边 n 宽，自身左边界右移、宽度减小，返回切下的那块 |
| `cut_right(n)` / `cut_top(n)` / `cut_bottom(n)` | 同上，其余三个方向 |
| `center_y(h)` / `center_x(w)` | 在本盒子里**跨轴居中**一个 h 高 / w 宽的盒子，另一根轴照抄 |
| `center(w, h)` | 居中一个 w×h 的盒子 |
| `intersect(other)` | 交集；不相交时宽高都为 0（`empty()` 为真） |

`cut_*` 从边缘分配空间并修改原矩形，调用前要确认剩余宽高足够，它不会自动限制切下的尺寸。
`inset`、`offset` 和 `center_*` 返回新矩形，保留原矩形。
`center_y/center_x` 专治「布局器切出来的盒子比控件大」：hbox 的横切片是整行高，
往里放一个方形按钮或一行文字时，别再写 `r.y + 17` 这种常量（行高一改就偏）。

### 1.3 其它枚举

```cpp
enum class Align  { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };
enum class Cursor { Arrow, Hand, IBeam, ResizeH, ResizeV, Text };

enum Key {
    KEY_NONE = 0,
    KEY_BACKSPACE = 8, KEY_TAB = 9, KEY_ENTER = 13, KEY_ESC = 27, KEY_SPACE = 32,
    KEY_DELETE = 127,
    KEY_LEFT = 0x1000, KEY_RIGHT, KEY_UP, KEY_DOWN,
    KEY_HOME, KEY_END, KEY_PAGEUP, KEY_PAGEDOWN,
    KEY_SHIFT, KEY_CTRL, KEY_ALT, KEY_SUPER,
    KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6,
    KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12, KEY_COUNT
};
```

### 1.4 `Input`（帧内读取）

```cpp
const aino::Input& in = ui.input();
```

`input()` 默认屏蔽当前调用层被浮层、裁剪或测量模式遮挡的鼠标按键、滚轮、连击和拖拽状态，
不会消费原始事件；同一帧内的浮层内容仍能读取它们。鼠标坐标与键盘状态保持不变。
自绘 hover 使用 `ui.hovered(box)`，或先判断 `ui.pointer_available()`，不要仅靠坐标包含测试。
自绘拖拽在 `pointer_available()` 为 false 时应取消，不要把被屏蔽的 `down == false` 当成正常松手提交。
输入引用只用于当前调用层；进入 popover/deferred 回调后重新调用 `input()`。

`ui.raw_input()` 显式返回未过滤的帧输入，仅用于全局快捷键、弹层关闭检测等输入管理逻辑。
普通按钮、歌词和进度条不应通过它绕过遮挡。

| 字段 | 说明 |
|---|---|
| `mouse` | 逻辑坐标（已除 DPI 缩放） |
| `mouse_prev` / `mouse_delta` | 上一帧位置 / 本帧位移 |
| `wheel` | 本帧滚轮增量，向上为正 |
| `down[3]` / `pressed[3]` / `released[3]` | 下标 0/1/2 分别为左/右/中键；按住 / 本帧按下 / 本帧抬起 |
| `double_click` / `click_count` | 双击标志 / 连击次数 |
| `key_down[]` / `key_pressed[]` | 当前是否按住 / 本帧是否首次按下，用 `KEY_*` 作下标 |
| `key_repeat[]` / `key_times(k)` | 本帧自动重复次数 / 本帧首次按下与重复次数之和 |
| `key_hit(k)` | 本帧有首次按下或自动重复 |
| `ctrl_of(k)` / `shift_of(k)` / `alt_of(k)` | 本帧首次按下该键时的修饰键状态 |
| `text_input` | 本帧提交的 UTF-8 文本，可能包含 Tab |
| `text_edits` | 按到达顺序保存输入法提交和删除周边文本的操作 |
| `pointer_hover` / `touch_scrolling` | 当前指针能否悬停 / 触摸是否已进入滚动 |
| `shift()/ctrl()/alt()/super()` | 修饰键快捷判断 |
| `mouse_drag_start` / `dragging` | 拖拽起点 / 是否在拖 |

---

## 2. `Style` 全部字段

颜色和多数尺寸字段用哨兵值表示未设置；布尔开关、对齐和 `press_scale` 等有独立默认值。
每个组件只读取它支持的字段。

| 字段 | 类型 | 默认值 | 含义 |
|---|---|---|---|
| `bg` | `Color` | `none()` | 填充色；按钮的 hover 保持此色，press 按亮度派生 |
| `fg` | `Color` | `none()` | 前景色（文字/图标） |
| `border_color` | `Color` | `none()` | 描边色。按钮在未指定线宽时默认补 1，显式设置 0 可关闭描边 |
| `border_width` | `float` | `-1.0f` | 描边宽度；`<0` = 用组件默认（多数是 0 或 1） |
| `radius` | `float` | `-1.0f` | 圆角；`<0` = 用主题对应组件的默认圆角 |
| `pad_x` | `float` | `-1.0f` | 水平内边距（`input`/`table`/`nav_item` 等读取；不统一作用于所有控件） |
| `pad_y` | `float` | `-1.0f` | 垂直内边距，供 `button` 和 `textarea` 使用 |
| `font_size` | `float` | `-1.0f` | 字号；`<=0` = 用组件/主题默认 |
| `font_weight` | `int` | `-1` | 字重 100..900；`<=0` = 默认；`>=600` 走粗体字面 |
| `italic` | `bool` | `false` | 预留斜体标志，当前文字后端不据此改变字形 |
| `disabled` | `bool` | `false` | 禁用交互并降低透明度；按钮表面/描边为 55%、标签为 45%，其它组件见各篇 |
| `variant` | `int` | `-1` | 语义变体 `0..6`，`-1` 表示由组件决定默认值 |
| `align` | `Align` | `Left` | 水平对齐 |
| `valign` | `VAlign` | `Middle` | 垂直对齐 |
| `align_set` | `bool` | `false` | 区分「用户显式指定」与「组件默认」—— 组件靠它决定要不要强制居中 |
| `valign_set` | `bool` | `false` | 同上，垂直方向 |
| `muted` | `bool` | `false` | 前景改用 `label2` |
| `placeholder` | `std::string` | `""` | 占位文本（`input` / `textarea` / `select` 用） |
| `wrap` | `bool` | `false` | 自动折行；`\n` 永远生效 |
| `line_gap` | `float` | `0.0f` | 行距附加量（0 = 直接用字体的行高） |
| `animated` | `bool` | `false` | spinner 可常驻；skeleton 需显式开启，且仍只在悬停时动 |
| `password` | `bool` | `false` | 单行输入以圆点显示，编辑值保留原文 |
| `row_sep` | `bool` | `false` | 条目行底分隔线 |
| `blur_radius` | `float` | `-1` | `glass()` 的背景模糊半径 |
| `press_scale` | `float` | `1.0f` | 按下时整体缩放，`1.0` = 不缩放 |
| `identity` | `uint64_t` | `0` | 控件的稳定 ID。0 表示使用控件默认的身份规则 |

### 2.1 设置样式

样式方法会修改当前对象并返回引用。可以逐行设置属性，再把样式传给组件。

```cpp
aino::Style title;
title.font(26);
title.semi_bold();
title.center();

ui.heading("设置", title_box, title);
```

| 方法 | 等价于 | 说明 |
|---|---|---|
| `color(c)` | `fg = c` | 前景色 |
| `background(c)` | `bg = c` | 填充色 |
| `stroke(w, c)` | `border_width = w; border_color = c` | 描边 |
| `corner(r)` | `radius = r` | 圆角 |
| `padded(x, y)` | `pad_x = x; pad_y = y` | 内边距 |
| `padding(v)` | `pad_x = pad_y = v` | 等距内边距 |
| `font(size)` | `font_size = size` | 字号 |
| `weight(w)` | `font_weight = w` | 字重 |
| `bold()` | `font_weight = 700` | 粗体 |
| `semi_bold()` | `font_weight = 600` | 半粗 |
| `medium()` | `font_weight = 500` | 中等 |
| `normal_weight()` | `font_weight = 400` | 常规 |
| `italicized()` | `italic = true` | 设置预留的斜体标志 |
| `left()` / `center()` / `right()` | `align = ...; align_set = true` | 水平对齐，**会置 `align_set`** |
| `top()` / `middle()` / `bottom()` | `valign = ...; valign_set = true` | 垂直对齐 |
| `muted_text()` | `muted = true` | 前景用 muted 色 |
| `hint(s)` | `placeholder = s` | 占位文本 |
| `off()` | `disabled = true` | 禁用 |
| `secret(on = true)` | `password = on` | 密码输入 |
| `row_lines()` | `row_sep = true` | 条目分隔线 |
| `blur(b)` | `blur_radius = b` | 材质模糊半径 |
| `scale_on_press(s)` | `press_scale = s` | 按压缩放 |
| `id(value)` | `identity = value` | 使用稳定的非零 ID，见 [06 交互](06-interactive.md) |
| `wrap_text(v = true)` | `wrap = v` | 自动折行 |
| `line_spacing(g)` | `line_gap = g` | 行距 |
| `animate(v = true)` | `animated = v` | spinner 显式持续播放；skeleton 仍只在悬停时推进 |

### 2.2 语义变体

```cpp
Style().primary()      // 0 Default     强调色填充
Style().secondary()    // 1 Secondary   浅灰填充
Style().outline()      // 2 Outline     中性填充 + 1px 描边
Style().ghost()        // 3 Ghost       透明底无描边，只有 hover 才出现底色
Style().destructive()  // 4 Destructive 中性底、红字（危险操作）
Style().link()         // 5 Link        透明底，前景用 tint
Style().standard()     // 6 Standard    中性实心表面
```

变体的取色完全来自 `Theme`，对照表：

| 变体 | 底色 | 前景 | 描边 | hover / press 怎么来 |
|---|---|---|---|---|
| `Default` | `tint` | `tint_foreground` | 顶部白色高光 | hover = `tint`；press = `tint.darken(0.12)` |
| `Secondary` | `fill2` | `label` | — | hover = `fill2`；press = `fill_press` |
| `Outline` | `fill2` | `label` | `separator` 1px | hover = `fill2`；press = `fill_press` |
| `Ghost` | 透明 | `label` | — | hover = `fill3`；press = `fill2` |
| `Destructive` | `fill2` | `red` | — | hover 保持 `fill2`，按下使用 `fill_press` |
| `Link` | 透明 | `tint` | — | 始终无填充 |
| `Standard` | `fill_hover.over(control_bg)` 中性实心填充 | `label` | 无默认描边或顶部高光 | hover 保持底色；press = `fill_press.over(底色)` |

该表对应按钮共用的 `make_skin()`；其它组件可能只支持部分变体。
Gallery 的“标准”使用 `standard()` 的中性实心表面，“次要”使用 `secondary()` 的半透明 `fill2`。
`standard()` 与其它变体一样支持显式背景、前景、描边和圆角覆盖；默认按钮仍为强调色 `Default`。

**自定义 `bg` 的按下色规则**（`detail::press_color`）：

```
luminance > 0.5  →  press = darken(0.13)
luminance <= 0.5 →  press = lighten(0.24)
```

自定义背景令 base 与 hover 都使用 `bg`，不会额外派生悬停色。

### 2.3 显式覆盖优先

`make_skin` 的覆盖顺序（后者赢）：

```
variant 决定 base/fg/border
  → st.bg 覆盖 base/hover（并重算 press）
  → st.fg 覆盖 fg
  → st.muted 覆盖 fg 为 label2
  → st.border_color 覆盖 border（并补 border_w=1）
  → st.border_width >= 0 覆盖 border_w
  → st.radius 覆盖 radius
```

在 `primary()` 后调用 `background(red)` 会得到红底和主按钮的前景色。危险操作可用 `destructive()`，它使用中性底和红字。

---

## 3. `Theme` 颜色与度量

### 3.1 原生语义色

颜色以 RGBA 保存。透明标签和填充应合成在当前表面上，不等同于固定灰色。

| 字段 | 浅色 / 深色 | 用途 |
|---|---|---|
| `label` | 黑 / 白，alpha 217 | 主标签 |
| `label2` | 黑 alpha 128 / 白 alpha 140 | 次要文字 |
| `label3/label4/label5` | 黑 / 白，alpha 64/26/13 | 低强调文字 |
| `fill/fill2/fill3/fill4/fill5` | 黑 / 白，alpha 26/20/13/8/5 | 五级叠加填充 |
| `fill_hover/fill_press` | 黑 / 白，alpha 38/44 | 状态填充 |
| `window_bg` | `#FFFFFF` / `#1E1E1E` | 窗口背景 |
| `control_bg` | `#FFFFFF` / `#282828` | 控件表面 |
| `sidebar_bg/title_bg` | `#EAEAEA` / `#1E1E1E` | 侧栏和工具栏 |
| `popover_bg/tooltip_bg` | `#F6F6F6` / `#282828` | 浮层表面 |
| `separator` | 黑 / 白 alpha 26 | 分隔线 |
| `tint` | `#0084F7` / `#0A95FF` | 默认强调色（浅色 / 深色） |
| `tint_foreground` | 白色 | 强调色上的文字 |
| `track` | 黑 alpha 18 / 白 alpha 10 | 环形进度轨道 |
| `shadow_color` | 黑 alpha 64 / 150 | 阴影 |
| `tooltip_stroke` | 透明 / 白 alpha 38 | 气泡边缘 |
| `scrollbar` | 黑 alpha 128 / 白 alpha 140 | 滚动滑块 |
| `table_sel` | `#0165E2` / `#0158D2` | 默认活动选中行 |
| `table_sel_inactive` | 黑 alpha 36 / 白 alpha 46 | 失焦选中行 |
| `row_alt` | 黑 / 白 alpha 13 | 交替行填充 |
| `overlay` | `(171,171,171,153)` / `(23,23,23,158)` | 可选遮罩 token，dialog 不自动使用 |

强调色板包括 `blue/red/orange/yellow/green/mint/teal/cyan/indigo/purple/pink/brown/gray`。
`track_well()` 返回随浅深色变化的中性凹槽色，`is_dark()` 依据窗口背景亮度判断。

### 3.2 表面与交互色

| 字段 | 用途 |
|---|---|
| `card_bg` | 分组卡片表面：浅色为 `control_bg`，深色为 `#252525` |
| `on_red` | 红色表面上的文字 |
| `input_border` | 编辑框边线 |
| `focus_ring` | 聚焦指示环 |

### 3.3 尺寸

| 档位 | Mini | Small | Medium | Large | XL |
|---|---|---|---|---|---|
| `size_h` | 16 | 20 | 24 | 28 | 36 |
| `size_radius` | 4 | 5 | 6 | 7 | 9 |
| `size_font` | 10 | 11 | 13 | 13 | 13 |
| `size_line` | 13 | 14 | 16 | 16 | 16 |
| `size_padx` | 7 | 10 | 16 | 16 | 16 |
| `size_pady` | 2 | 3 | 4 | 6 | 10 |

高度通过 `size_h[0..4]` 读取。
默认 `radius=6`、`radius_sm=4`、`radius_lg=10`、`radius_xl=12`、`radius_full=9999`，
`font_size=13`、`line_height=16`、`pad_x=16`、`pad_y=4`、`corner_smoothing=0.6`。
组件可按尺寸使用自己的几何规则，不代表每个组件都直接读取所有 token。

### 3.4 字体

`font_family` 为空时使用平台默认无衬线字体。Windows 优先 Segoe UI Variable Text /
Segoe UI，中文由系统字体链接兜底；Linux 使用 fontconfig 的 sans 与逐字字体兜底；
macOS 使用 CoreText。`font_family_mono` 控制 `code_block` 和公开等宽绘图通道，
不改变普通 label/table 的比例字体。

`WindowConfig::font_path` 接受完整文件路径，也接受 `segoeui.ttf`、`Menlo.ttc`、
`DejaVuSans.ttf` 等文件名：先查当前工作目录，再查以下常见目录；默认字体仍由系统匹配，
不需要给正文硬编码某个文件。显式给出的目录不存在时不会换成另一个同名字体。

| 系统 | 字体文件搜索目录 |
| --- | --- |
| Windows 10/11 | 系统 Windows 目录下的 `Fonts`；`%LOCALAPPDATA%/Microsoft/Windows/Fonts`；`%APPDATA%/Microsoft/Windows/Fonts` |
| macOS | `~/Library/Fonts`、`/Library/Fonts`、`/System/Library/Fonts`、`/System/Library/Fonts/Supplemental`、`/Network/Library/Fonts` |
| Linux | `$XDG_DATA_HOME/fonts`（默认 `~/.local/share/fonts`）、`~/.fonts`、`$XDG_DATA_DIRS` 下的 `fonts`（默认 `/usr/local/share/fonts` 与 `/usr/share/fonts`）；补充常见 `truetype`、`opentype`、`TTF`、`OTF`、Noto、DejaVu、Liberation、Ubuntu、WenQuanYi、Droid 等子目录 |

Windows 路径支持 `%WINDIR%` 等环境变量；macOS/Linux 支持 `~/`。字体目录不做递归扫描，
发行版自定义位置应提供完整路径。macOS 仍通过 CoreText、Linux 仍通过 fontconfig 处理默认家族及缺字回退；
上述文件名查找不会自动安装字体，也不会把系统图标字体替换为正文。

### 3.5 自定义强调色

```cpp
aino::Theme t = aino::Theme::light();
t.set_tint(t.purple);
win.set_theme(t);
```

`set_tint(c)` 同步 `tint/tint_foreground`、`focus_ring`、`table_sel`。
中性悬停填充使用 `fill3`。应用保存色板索引，切换浅深色后对新主题再次调用此方法。
`same_as()` 比较全部颜色、尺寸表、度量与字体，`set_theme()` 不会对相同值重复排帧。

---

## 4. 属性生效规则

不同组件读取不同字段。常见规则如下，精确支持范围见组件章节：

### 4.1 常见字段

`disabled`（除纯展示类外）、`radius`、`bg`、`fg`、`border_color`、`border_width`、
`font_size`、`font_weight`、`align`、`valign`、`muted`、`variant`。

`label` 沿用 `Style` 的对齐方式，默认靠左、垂直居中。`button` 默认居中，
调用 `left()`、`top()` 等方法可以更改对齐。`badge`、`icon_button` 和 `kbd`
固定居中。`input` 中的文字固定靠左、垂直居中。

### 4.2 部分组件才读的

| 字段 | 读取它的组件 |
|---|---|
| `pad_x` | `button` `input` `textarea` `nav_item` `table` `dialog` `alert` `item` `toggle_button` `menu` 等 |
| `pad_y` | `button` `textarea` |
| `placeholder` | `input` `textarea` `select` `combobox` `image_well` 等 |
| `wrap` / `line_gap` | `draw_text` `label` `heading` `subheading` `muted_text`。`alert` 与 `dialog` 的正文使用组件内部的折行设置 |
| `press_scale` | `button` |
| `animated` | `spinner` `skeleton` |

### 4.3 组件的默认值表

组件默认圆角、字号和内边距见 `04`~`08` 的对应章节。

---

## 5. 系统图标

控件与示例优先使用 `SystemIcon`。Windows 使用 Segoe Fluent Icons，缺失时尝试
Segoe MDL2 Assets；macOS 使用 SF Symbols；X11/Wayland 使用系统图标主题的 symbolic 图标。
Android 使用基础图元绘制符号。各平台均不需要第三方图标字体。

```cpp
auto toolbar = ui.hbox(toolbar_box, 8);
const auto slot = toolbar.next(24);
const auto box = slot.center_y(24);
if (ui.button("", box, aino::Style().ghost())) {
    win.close();
}
ui.system_icon(aino::SystemIcon::Close, box.inset(4), ui.theme().label);
```

方形按钮需传相同宽高。`system_icon()` 只绘制，按钮负责命中和状态。
`icon_button(glyph, box)` 支持应用自定义的 UTF-8 字符，字形依赖所选字体，
不会自动把任意字符替换为系统图标。系统图标栅格尺寸最大 512 物理像素，掩膜缓存最多 8 MiB。
