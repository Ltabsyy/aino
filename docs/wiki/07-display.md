# 07 · 展示类组件

本篇介绍展示组件、可交互的折叠标题、条目与分页控件。示例中的 `col` 是父容器的纵向布局。
未交互、未显式启用动画时保持静止；spinner 默认悬停才转，`.animate()` 可显式持续播放。

```cpp
void avatar    (const std::string& text, const Rect& box, const Style& st = Style());
void spinner   (const Rect& box, const Style& st = Style());
void alert     (const std::string& title, const std::string& description, const Rect& box, const Style& st = Style());
void breadcrumb(const std::vector<std::string>& items, const Rect& box, const Style& st = Style());
void kbd       (const std::string& text, const Rect& box, const Style& st = Style());
bool accordion (const std::string& title, bool* open, const Rect& box, const Style& st = Style());
void table     (const std::vector<std::string>& headers, const std::vector<std::vector<std::string>>& rows,
                const Rect& box, const Style& st = Style());
void sparkline (const std::vector<float>& values, const Rect& box, const Style& st = Style());
void bars      (const std::vector<float>& values, const Rect& box, const Style& st = Style());
```

---

## 1. `avatar` —— 圆形头像

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 形状 | 圆形，直径 = `min(box.w, box.h)` |
| 底色 | `st.bg` → 否则 `theme.fill`（10% 叠加填充） |
| 字号 | `st.font_size` → 否则 `d * 0.42`（随直径缩放） |
| 字重 | 600（固定） |
| 前景 | `st.fg` → 否则按与窗口背景合成后的亮度选 `theme.label` / 白色 |
| 描边 | **默认 1px `theme.separator`**；`st.border_width` 可改粗细（写 0 关掉），`st.border_color` 改色 |

**生效的属性**：`bg` `fg` `border_color` `border_width` `font_size` `disabled`

取的是文本的**第一个码点**（不是第一个字节，所以中文不会被截半）。空串显示 `?`。

```cpp
auto row = col.hbox(48, 12);
ui.avatar("张伟", row.next(48));
ui.avatar("A", row.next(40), aino::Style().background(aino::Color::hex(0x2563EB)));
ui.avatar("李", row.next(48), aino::Style().stroke(2, aino::Color::white()));
```

上面第二个头像分到 40×48 的空间，组件用短边作直径，绘制一个居中的圆。

默认描边保证浅色容器中的轮廓可辨。使用 `Style().stroke(0, aino::Color::none())` 可关闭。

---

## 2. `spinner` —— 加载指示器

| 项 | 默认值 |
|---|---|
| 返回 | 无；**只在鼠标悬停（或 `animate()`）时请求重绘** |
| 底环色 | `theme.fill3` |
| 旋转弧色 | `theme.tint` |
| 线宽 | `max(1.5, d * 0.12)` |
| 半径 | `d * 0.5 - 1.5` |
| 最小尺寸 | 短边须大于 6 个逻辑单位 |
| 角速度 | `4.6 rad/s`（约 0.73 圈/秒） |
| 拖尾 | 整圈连续 alpha，最暗处保留 14%，无断开的端点 |

**生效的属性**：`bg`（弧色）`border_color`（底环色）`disabled` `animated`

### 环形绘制

底环与周期性 alpha 拖尾直接按距离场扫描，每个像素只合成一次，避免短线段连接处叠色。
像素断言见 `tools/probe/arc_probe.cpp`。

### 什么时候转

默认只在鼠标悬停时转。调用 `animate()` 后，无需悬停即可播放。
组件禁用、完全滚出裁剪区，或当前层的指针输入被浮层阻挡时，组件暂停播放。

```cpp
ui.spinner(box);                             // 悬停才转（默认）
ui.spinner(box, aino::Style().animate());    // 无需悬停
ui.spinner(box, aino::Style().background(aino::Color::hex(0x16A34A)));   // 绿色
```

历史测量（2026-10-17，460×300 窗口，单个 spinner；不代表当前版本耗时）：

| 条件 | 帧 | CPU |
|---|---|---|
| 默认，不悬停 | **0** | **0.00%** |
| 默认，悬停 | 约 41fps | 4.39% |
| `.animate()`，一直转 | 约 39fps | 0.52%~2.60%（随窗口可见性） |

> 建议尺寸 **16~28px**。太大时线宽会跟着变粗（`d * 0.12`），观感会笨重。

---

## 3. `alert` —— 提示条

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 底色 | **不铺底**（见下）；`st.bg` 显式给了才画；`variant == Secondary` 时用 `theme.fill4` |
| 描边 | **无**（macOS 不用边框分层） |
| 圆角 | 10（只在铺底时可见） |
| `pad_x` | **12**（同时用于垂直内边距） |
| 字号 | `theme.font_size` |
| 符号 | 系统符号：`info.circle`（中性 50%）/ `exclamationmark.triangle`（系统红） |
| 标题 | 600 字重，默认 `theme.label`，可用 `st.fg` 覆盖 |
| 描述 | 400 字重，色 `label2`，**自动折行** |

**生效的属性**：`bg` `fg` `radius` `pad_x` `font_size`
`variant`（`Default` / `Secondary` / `Destructive`）`disabled`

默认只显示系统符号、标题和描述。显式指定背景或使用 Secondary 时绘制淡底；Destructive 改变符号颜色，标题保留标签色。

### 三个变体

```cpp
ui.alert("提示", "默认：只有符号和文字，没有任何面",          box);
ui.alert("提示", "次要：3% 淡底（少数需要分块的地方才用）",   box, aino::Style().secondary());
ui.alert("错误", "危险：符号转系统红，标题仍是 label 色",      box, aino::Style().destructive());
```

符号使用 `SystemIcon::Info` / `SystemIcon::Warning`，由平台系统图标通道绘制。

### 高度必须量

描述会折行，所以高度要用 `alert_height` 算：

```cpp
const char* t = "提示";
const char* d = "这是一条比较长的说明文字，用来验证正文在给定宽度下的折行与裁剪行为。";
const aino::Style st = aino::Style().font(13.0f);
ui.alert(t, d, col.next(ui.alert_height(t, d, 380.0f, st)), st);
```

`alert_height(title, description, width, style)` 用的是与绘制完全相同的折行代码，
所以给多少就显示多少，不会裁掉最后一行。

`description` 传空串时退化成「图标 + 单行标题」的紧凑样式，高度可以给 `box.h`。

---

## 4. `breadcrumb` —— 面包屑

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 字号 | `theme.font_size` |
| 最后一段 | 500 字重 + `theme.label` |
| 其它段 | 400 字重 + `label2` |
| 分隔符 | 系统 Next 符号，间距 **14px** |
| 裁剪 | 自动裁到 `box` |

**生效的属性**：`fg`（最后一段色）`font_size` `disabled`

```cpp
ui.breadcrumb({"首页", "组件", "展示补充"}, col.next(20.0f));
```

宽度按各段文字真实宽度累加，**不自动缩放**。段太多会超出 `box` 被裁掉。
需要「超出显示 …」的话自己截断 `items`。

---

## 5. `kbd` —— 键帽提示

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 底色 | `theme.fill3` |
| 描边 | 默认无；显式 `st.border_color` 时绘制细边，无加厚下沿 |
| 圆角 | **4** |
| 字号 | 11，可用 `st.font_size` 覆盖 |
| 字重 | 500 |
| 前景 | `label2` |

**生效的属性**：`bg` `fg` `border_color` `radius` `font_size` `disabled`

```cpp
auto keys = col.hbox(26, 6);
ui.kbd("Ctrl", keys.next(44));
ui.kbd("Esc", keys.next(36));
```

> 组合键（`Ctrl+S`）不要写进一个 `kbd`，拆成两个键帽中间加 `+` 更像原生。
> 宽度不会自适应文字，建议 `text_width + 16`。

---

## 6. `accordion` —— 折叠面板

```cpp
bool accordion(const std::string& title, bool* open, const Rect& box, const Style& st = Style());
```

| 项 | 默认值 |
|---|---|
| 返回 | `true` = 本帧切换了展开状态 |
| 标题行高 | `min(box.h, max(fs + 8, 24))` |
| 标题左缩 | **22px**，箭头位于行首 |
| 箭头 | 系统 ChevronDown / Next，随展开状态变化 |
| hover 底色 | `theme.fill3` 随悬停淡入 |
| 圆角 | `theme.radius_sm`（4） |
| 焦点环 | `theme.focus_ring` |

**生效的属性**：`fg` `font_size` `radius` `disabled`

### 只画标题行，内容由你画

这是立即模式的关键差异：`accordion` **不管理内容**，它只画标题行并翻转 `*open`。
内容要你自己在 `*open` 为真时紧接着画。

```cpp
bool changed = ui.accordion("高级设置", &s.advanced_open, col.next(44.0f));
if (s.advanced_open) {
    const aino::Rect content = col.next(24.0f + 10.0f + 22.0f);
    aino::Stack inner = ui.vbox(content, 10.0f);
    ui.input(&s.api_key, inner.next(24.0f), aino::Style().hint("API Key"));
    ui.checkbox(&s.dry_run, "试运行", inner.next(22.0f));
}
```

标题区域和内容区域分别分配高度；上例始终为标题分配 44，再在展开分支中为内容分配空间。
不要把内容高度也传给标题行。`Stack::next()` 不会自动扩张容器。

---

## 7. `table` —— 表格

```cpp
void table(const std::vector<std::string>& headers,
           const std::vector<std::vector<std::string>>& rows,
           const Rect& box, const Style& st = Style());
```

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 表头高 | `max(fs + 10, 24)` |
| 行高 | `max(fs + 7, 20)` |
| 列宽 | **一律等分** `box.w / cols` |
| 表头底 | 默认不铺底；显式 `st.bg` 时铺底 |
| 表头字 | 字号 11、字重 **600**、色 `label2` |
| 列分隔线 | 无竖线 |
| 斑马纹 | 显式 `st.bg` 时，奇数行使用 `theme.row_alt` |
| 行分隔线 | 表头下方与相邻数据行之间绘制 `theme.separator`，宽 1 |
| 单元格 `pad_x` | **12** |
| 外框 | 默认无外描边 |
| 裁剪 | 自动裁到 `box`，超出高度的行不画 |

**生效的属性**：`bg`（表头底、启用交替行）`fg`（正文色）`font_size` `pad_x` `radius` `disabled`
每列根据第一个非空单元格确定是否为数字列，表头和正文一起对齐。数字列右对齐。

```cpp
std::vector<std::string> heads = {"项目", "数值", "状态"};
std::vector<std::vector<std::string>> rows = {
    {"渲染帧",   "6.4 ms", "正常"},
    {"空闲 CPU", "0.00%",  "达标"},
};
ui.table(heads, rows, col.next(160.0f), aino::Style().font(12.0f));
```

### 已知限制

- 列宽固定等分，不能单独设置。需要自定义列宽时，用布局器、文本与图元组合绘制。
- `rows` 每行的列数可以与 `headers` 不同（少的部分不画，多出来的被忽略）。
- `headers` 为空时按 `rows` 中最大的列数排版，仍保留表头高度和分隔线。
- 表格没有内置滚动条。行多时可用 [通用滚动区](03-layout.md#4-滚动)，内容高度为
  `表头高度 + 行数 * 行高`，表格起点为 `viewport.y - sc.y()`。

---

## 8. `sparkline` —— 折线走势

```cpp
void sparkline(const std::vector<float>& values, const Rect& box, const Style& st = Style());
```

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 最少点数 | 2（少于 2 直接不画） |
| 纵向归一化 | 自动取 `min/max`，全部相等时人为撑开 ±1 |
| 内边距 | 四周 **2px** |
| 线色 | `st.bg` → 否则 `theme.tint` |
| 线宽 | `st.border_width > 0` 时用它，否则 **1.8** |
| 区域填充 | 线下方三角面，alpha **30**（`disabled` 时 14） |
| 只要裸线 | 传 `Style().ghost()`（判断条件是 `variant != Ghost`） |

**生效的属性**：`bg`（线色）`border_width`（线宽）`variant`（Ghost = 无填充）`disabled`

```cpp
ui.sparkline(trend, col.next(120.0f));
aino::Style line;
line.ghost();
line.background(aino::Color::hex(0x2563EB));
ui.sparkline(trend, col.next(120.0f), line);
```

> 它**不画坐标轴、不画网格、不画点**。这是 sparkline 的定义（"词语级别的迷你图"）。
> 需要坐标轴就用 `draw_line` + `label` 自己搭。

---

## 9. `bars` —— 迷你柱状图

```cpp
void bars(const std::vector<float>& values, const Rect& box, const Style& st = Style());
```

| 项 | 默认值 |
|---|---|
| 返回 | 无 |
| 归一化 | 按 `max(|v|)` 缩放，所以**支持负值** |
| 柱间距 | `max(2, box.w * 0.02)` |
| 柱宽 | 剩余宽度等分 |
| 圆角 | `st.radius` → 否则 `min(3, 柱宽/2)` |
| 正值色 | `st.bg` → 否则 `theme.tint` |
| 负值色 | `theme.fill3`（一眼区分"掉下去的那几根"） |
| 最小高度 | 1px（值为 0 也画一条，避免"消失"） |

**生效的属性**：`bg`（正值色）`radius` `disabled`

```cpp
ui.bars({12, 30, 22, 48, -18, 36}, col.next(120.0f));
```

所有值都接近 0 时（`max(|v|) < 1e-6`）直接不画 —— 避免画出一堆 1px 线头。

---

## 10. 组合示例：指标卡

```cpp
void metricRow(aino::Ui& ui, const aino::Rect& area, const std::vector<float>& trend) {
    auto content = area.center_y(42);
    const auto badge = content.cut_right(70);
    content.cut_right(16);
    auto columns = ui.hbox(content, 16);

    auto profile = columns.hbox(240, 12);
    ui.avatar("张", profile.next(40));
    auto labels = ui.vbox(profile.fill(), 4);
    ui.label("周活跃用户", labels.next(20));
    ui.breadcrumb({"分析", "用户", "周活"}, labels.next(18));

    auto chart = ui.vbox(columns.fill(), 2);
    ui.heading("1,284", chart.next(24), aino::Style().font(20));
    ui.bars(trend, chart.fill());
    ui.badge("+12.4%", badge.center_y(24));
}
```

本例适用于宽行。布局先给右侧徽标留出宽度，再分配名称和趋势图。窄窗口下可把趋势图移到下一行。

---

## 11. 条目、空状态与分页

### 11.1 `item` —— 一行条目

```cpp
// 标题 + 描述 + 尾部文字（尾部可以留空）
if (ui.item("张伟", "zhangwei@example.com", "管理员", col.next(52)))
    open_detail();
```

| 项 | 行为 |
|---|---|
| 整行 | 可点（`interact` 覆盖整个 `box`），返回 true 表示本帧被激活 |
| 悬停 | `theme.fill3.scaled_alpha(t_h)` |
| 内边距 | `st.pad_x`，否则 10px |
| 一行 / 两行 | `description` 为空 → 单行（`fs` / 500）；否则标题 `fs` / 500 + 描述 11 / 400，两行整体在 `box` 里垂直居中，行间 2px |
| 尾部文字 | 右对齐、`fs-1`、`label2`，宽度按实测 + 12 |

它的高度完全由 `box.h` 决定 —— 两行模式需要约 `line_height(fs) + 2 + line_height(11)`，
给少了会挤。52px 可为两行内容保留较充足的间距。

### 11.2 `empty_state` —— 空状态

```cpp
ui.empty_state("还没有通知", "有事时会出现在这里", col.next(160));
```

标题与描述在给定区域中居中排列，不绘制边框或背景：

| 段 | 字号 / 字重 | 颜色 |
|---|---|---|
| 标题 | `fs + 1` / 500 | `st.fg` → 否则 `theme.label` |
| 描述 | `fs - 1` / 400 | `label2` |

左右各留 16px 不画字。`description` 可以留空，那时只有标题。它**没有交互**，
所以不需要 `*` 参数，也不返回值。

### 11.3 `pagination` —— 页码器

```cpp
int page = 0;
if (ui.pagination(&page, 20, col.next(36))) reload(page);
```

| 项 | 行为 |
|---|---|
| 槽位数 | **恒定 7 个**（`总页数 > 7` 时） |
| 布局 | 首 · … · 当前 · … · 末（靠近两端时自动改成「1 2 3 … 末」或「首 … 倒数三 二 末」） |
| 槽宽 | `min(box.h, box.w / 槽位数)`，整排水平居中 |
| 当前页 | 强调色 23% 胶囊底 + 主标签色 |
| 省略号 | **只画不 `interact`** —— 点了没意义，就不做成假控件 |
| 上下页箭头 | `SystemIcon::Prev` / `Next` |
| 返回 | 本帧是否翻页（`*page` 已写好） |

> 槽位数之所以恒定，是因为早期版本按"当前页附近三页"排：翻页时槽位数会从 8 变 6，
> 整排按钮跟着左右跳，用户点第二下就点偏。固定成 7 个之后，翻页只有内容变、位置不动。

## 12. `image_well` —— 图片占位

```cpp
ui.image_well(col.next(100), aino::Style().hint("选择图片"));
```

绘制 `fill3` 底、1px `separator` 细边、系统图片符号及居中说明，默认圆角 `radius_lg=10`，
说明字号 11。支持 `radius` 与 `placeholder`，默认说明为“拖入图片”。
它是只读展示，不处理点击、文件拖放或文件选择；这些行为由应用单独接入。
