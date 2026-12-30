# 03 · 布局

**优先使用布局，只有现有布局 API 无法表达时才手写位置。** 用窗口客户区或父容器作为起点，
通过 `vbox` 逐行分配高度，`hbox` 逐列分配宽度。把间距交给布局器，控件直接使用分配到的区域。

[计数器](../../examples/counter.cpp) 只需要一列和一行。下面的代码先给数字留出一行，再平分按钮行。

```cpp
const aino::Rect view(0, 0, ui.width(), ui.height());
const auto card = view.inset(32, 28);
ui.clear(aino::Color::hex(0xF5F5F7));
ui.fill_rect(card, ui.theme().control_bg, 12);

auto column = ui.vbox(card, 24, 24);
const auto number_box = column.next(56);
const auto buttons = ui.hbox(column.fill(), 12);

if (ui.button("+1", buttons.part(0, 2))) {
    ++count;
}
if (ui.button("Reset", buttons.part(1, 2), reset_style)) {
    count = 0;
}

const auto text = std::to_string(count);
ui.heading(text, number_box, number_style);
```

`count` 和样式在帧回调外定义，完整程序见[快速开始](01-quickstart.md)。
修改卡片宽度时，按钮宽度会随之变化，间距保持 12。
设置页右侧控件可先用 `cut_right` 预留宽度，再在剩余空间安排标题与说明。
曲线、坐标轴等自绘内容也先分配绘图区，再在区内计算坐标。

## 1. 构造

```cpp
aino::Stack col = ui.vbox(box, gap, pad);
aino::Stack row = ui.hbox(box, gap, pad);
```

| 参数 | 说明 |
|---|---|
| `box` | 可用区域（逻辑坐标） |
| `gap` | 元素间距，默认 0 |
| `pad` | 内边距，默认 0。正值先对 `box` 做 `inset(pad)` |

`Stack` 按值保存剩余区域、方向、间距和待插入间距的标志。复制后两个布局独立推进。
`next_text` 会使用创建布局的 `Ui` 测量文字。

---

## 2. 全部方法

| 方法 | 说明 |
|---|---|
| `vertical()` | 是否是纵向 |
| `rest()` | 剩余区域。**已结算待垫的 gap**，即「下一个元素的起始位置」；只读不消费 |
| `remain()` | 剩余量（纵向返回高度，横向返回宽度） |
| `valid()` | 剩余区域的宽和高都大于 0，尚未扣除待插入的间距 |
| `next(size)` | 沿主方向切走 `size`；**超出剩余时收窄，绝不溢出** |
| `next_frac(f)` | 按**当前剩余空间**的比例切，`0.5` = 一半 |
| `next_text(s, extra=0, font_size=0, weight=-1)` | 按 `s` 的真实文字宽度 + `extra` 切（横向布局里做「刚好包住文字」的格子） |
| `fill()` | 吃掉全部剩余空间 |
| `skip(amount)` | 先扣除待插入的间距，再留出指定空隙，不返回矩形 |
| `part(i, n)` | **不改游标**，把剩余区等分成 `n` 份、份间留 `gap`，取第 `i` 份（0 基） |
| `vbox(box, g=-1)` / `hbox(box, g=-1)` | 在指定区域开子布局；`g < 0` 继承当前 `gap` |
| `vbox(size, g=-1)` / `hbox(size, g=-1)` | 取出指定大小的区域，在其中创建子布局 |

### 2.1 `gap` 的语义细节

```cpp
// 假设父容器 area 的高度为 200。
auto column = ui.vbox(area, 10);
const auto first = column.next(30);   // 距顶部 0，高 30
const auto second = column.next(30);  // 距顶部 40，高 30
const auto rest = column.rest();      // 距顶部 80，还剩 120
const auto last = column.fill();      // 使用全部剩余空间
```

`rest()` 返回扣除间距后的可用区域，不移动游标。`fill()` 返回同样的区域，并将它用完。

### 2.2 超出剩余会被收窄

```cpp
// 假设父容器 area 的高度只有 50。
auto column = ui.vbox(area);
const auto first = column.next(40);   // 高 40
const auto second = column.next(40);  // 高 10
const auto third = column.next(40);   // 空矩形
```

`next` 按剩余空间限制分配的尺寸。剩余高度不足时，文字或按钮可能无法完整显示。
可以给窗口设最小尺寸，或将内容放进第 4 节的滚动容器。

### 2.3 等分：`part`

```cpp
auto c = ui.hbox(button_row, 12);
ui.button("左", c.part(0, 3));   // 宽度已按 3 等分并扣掉 2 个 gap
ui.button("中", c.part(1, 3));
ui.button("右", c.part(2, 3));
```

`part` 沿主轴等分剩余区域，`hbox` 分列，`vbox` 分行。它不移动游标。

### 2.4 嵌套

```cpp
const aino::Rect view(0, 0, ui.width(), ui.height());
auto root = ui.hbox(view);
auto side = root.vbox(200);
ui.nav_item("概览", true, side.next(34));
ui.nav_item("设置", false, side.next(34));

auto content = ui.vbox(root.fill());
ui.heading("标题", content.next(40));
```

`root.vbox(200.0f)` 是「切一块 + 在其中开子布局」的合并写法，等价于：

```cpp
const auto side_box = root.next(200);
auto side = root.vbox(side_box);   // 注意：用 root 开，能继承 gap
```

### 2.5 跨轴居中：别写 `y + 17`

`hbox` 里 `next(34)` 返回宽度 34、高度等于整行的区域。要放一个正方形按钮，
用 `center_y(34)` 在这一列里垂直居中。行高变化时，图标和文字仍然对齐。

```cpp
const auto tb = row.next(34.0f);              // 34 宽 × 整行高
ui.icon_button("", tb.center_y(34.0f)); // 在行里纵向居中，宽度照抄
ui.muted_text("浅色", row.rest());      // 剩余区域内垂直居中
```

- `center_y(h)` / `center_x(w)` / `center(w, h)`：把一个给定尺寸的盒子摆到中间。
- `Style` 的 `align` / `valign` 默认 `Left` / `Middle`。文字默认靠左并垂直居中，
  需要水平居中时给文字样式调用 `center()`。

---

## 3. 按文字测量宽度和高度

横向布局可以用 `next_text` 按文字宽度分配空间。多行文字先确定可用宽度，
再用 `text_height` 得到折行后的高度，最后用 `next` 分配。

```cpp
aino::Style body;
body.wrap_text();

const float h = ui.text_height(long_text, col.rest().w, body);
ui.label(long_text, col.next(h), body);
```

`text_height` 和 `draw_text` 共用折行规则。测量和绘制时要保持宽度与样式一致，
并确保 `col.remain()` 足以容纳完整高度。`alert` 可用 `alert_height` 测量。

```cpp
const float h = ui.alert_height(title, desc, col.rest().w, st);
ui.alert(title, desc, col.next(h), st);
```

### 一整个面板的高度：`begin_measure` / `end_measure`

排版包含多行文字和表单控件的面板时，可以先用同一套布局函数测量，再绘制背景和内容。
下面的 `draw_content` 根据实际内容依次取行，父容器 `area` 需要有足够的可用高度。

```cpp
constexpr float padding = 16;
const auto inner = area.inset(padding);
ui.begin_measure();
draw_content(ui, app, inner);
const auto used = ui.end_measure();

if (!used.empty()) {
    auto column = ui.vbox(area);
    const float height = used.bottom() - area.top() + padding;
    const auto panel = column.next(height);
    ui.panel(panel);
    draw_content(ui, app, panel.inset(padding));
}
```

测量按实际提交的区域计算外接矩形。内容要从顶部顺序布局，避免用 `fill()` 提前占满整个测量区域。
多行文本先用 `text_height()` 计算行高。若内容可能超出父容器，先计算完整内容高度并安排滚动，
不要用已被 `next()` 压缩的行高推断所需空间。嵌套滚动区域只计入视口可见的部分。

测量期间库不绘制像素、不响应交互、不登记延迟绘制，也不推进动画。
应用自己的计算、文件操作和网络操作仍会执行，布局函数中应避免这些副作用。

画廊布局报告通过 `AINO_LAYOUT_REPORT=<路径>` 输出当前卡片的名称、分类、位置和尺寸。
未搜索时为 17 个分类、48 张卡片。发布时的布局检查见 `tools/probe/gallery_layout_probe.cpp`。

---

## 4. 滚动

`scroll` 用视口和内容高度管理滚动。固定行高的虚拟列表可以用行数乘以行高得到总高度。
两种重载共用偏移、滚动条和裁剪逻辑。

**嵌套时滚轮只归最内层。** 滚轮事件是整窗一个，而滚动区可以套（内容区里再放一个
列表）。只按「鼠标在不在框里」判定的话，鼠标在内层列表上滚，外层内容区会一起滚 ——
两个滚动条同时动。判定用的是**上一帧**记录的滚动区矩形与嵌套深度：更深的一层含指针，
本层就让路。布局每帧基本一致，这个近似足够；第一帧没有记录，退化成老行为。
`textarea` 的纵向滚动由组件自己处理，但内容溢出时也会按所在嵌套深度登记为滚动区，
所以嵌在通用滚动区里时，指针在文本框中只滚它、移到外层才滚外层；内容不再溢出后
滚轮重新交给外层。与通用滚动区之间的嵌套一样，内层到达边界时不会自动把同一次滚轮
接力给外层，需要把指针移到外层。

### 4.1 通用：内容高度自己给

```cpp
// 视口固定，将滚动偏移应用到内容起点。
{
    constexpr int count = 40;
    constexpr float row_h = 28.0f;
    constexpr float gap = 10.0f;
    const float content_h = count * row_h + (count - 1) * gap;
    auto sc = ui.scroll(viewport, content_h);
    auto content = viewport.offset(0, -sc.y());
    content.h = content_h;
    auto rows = ui.vbox(content, gap);
    for (int i = 0; i < count; ++i) {
        ui.label("第 " + std::to_string(i + 1) + " 行", rows.next(row_h));
    }
}
```

滚动作用域必须按嵌套顺序析构，或调用 `sc.close()` 提前收尾。
句柄可移动构造，禁止移动赋值，避免覆盖尚未收尾的作用域。

| 项 | 说明 |
|---|---|
| 触发条件 | 滚轮**只有在鼠标位于视口内**时生效 |
| 步长 | 每格 44 个逻辑单位，小数滚动增量会累积 |
| 滚动条 | 滑块宽 7，右侧热区宽 15。使用 `theme.scrollbar`，悬停、拖动或键盘聚焦时可见，停止滚动后淡出 |
| 拖滑块 | 按比例改偏移；拖动中鼠标离开视口也继续跟（后端已 `SetCapture`） |
| 点轨道 | 滑块中心跳到点击处（Windows 传统行为，比"翻一页"少一次点击） |
| `sc.y()` | 当前作用域的偏移；作用域外用 `ui.scroll_offset(box)` 查询 |
| `sc.to(off)` | 程序化滚动，clamp 到合法范围 |
| `sc.content(h)` | 更新内容高度和偏移上限，不会重新排版已画出的内容 |
| 裁剪 | 视口自带 `push_clip`，内容不会画到外面 |

滚动条先处理按下和拖动，在作用域结束时绘制。即使列表行铺满整个宽度，
按住滚动条也不会触发行按钮。虚拟列表会用更新后的偏移决定本帧要画的行。

**裁剪同时限制绘制与命中。** 滚出视口的组件不能拦截视口外按钮。
控件完整可见但贴近裁剪边界时，焦点环会向内适配可用空间；部分滚出视口的控件
仍按视口裁剪。布局有足够空间时，焦点环保持原有的外扩外观。
内容超出视口时，滚动条可用 Tab 聚焦；方向键、Page Up / Down 和 Home / End 控制滚动。
组件在滚动作用域内按内容坐标生成 ID，滚动偏移不会重置 bool 状态、焦点和动画。
通用滚动区负责裁剪和偏移管理。使用 `vbox`、`hbox` 或手写坐标时，
在内容起点减去一次 `sc.y()`。虚拟列表回调中的 `row` 已经扣除偏移，直接传给控件即可。

### 4.2 虚拟：固定行高，只画可见行

```cpp
int drawn = ui.scroll(list_box, 100000, 26.0f, [&](int i, const aino::Rect& row) {
    ui.label("第 " + std::to_string(i + 1) + " 行", row);
});
// drawn ≈ 视口高度 / 行高，与 100000 无关
```

| 项 | 说明 |
|---|---|
| 回调 | **只对可见项调用**；不可见的项连布局都不做 |
| `row` | 已经算好屏幕位置（含滚动偏移），可直接当组件的 `box` |
| 返回值 | 本帧实际画了几项 —— 可以直接断言「只有一屏的量」 |
| 回顶/跳转 | `ui.scroll_to_index(box, 99999, row_h, n)`，只改偏移，不全量遍历 |
| 偏移记忆 | 和通用滚动**是同一份**：先 `scroll(box, h)` 再 `scroll(box, n, h, cb)`，滚到哪继续在哪 |

固定行高时，可见区间从 `floor(off / item_h)` 到 `ceil((off + h) / item_h) - 1`，
两端都包含在内，并限制在数据范围内。可变行高列表由应用维护各行的累计高度。

实测（`tools/probe/bigfeat_probe.cpp`）：**1000000 项，本帧绘制 10 项**。

### 4.3 只要区间，自己画

```cpp
int first, last;
const float off = ui.scroll_visible(box, n, row_h, &first, &last);
auto content = box.offset(0, first * row_h - off);
content.h = (last - first + 1) * row_h;
auto rows = ui.vbox(content);
ui.push_clip(box);
for (int i = first; i <= last; ++i) {
    ui.label(std::to_string(i + 1), rows.next(row_h));
}
ui.pop_clip();
ui.scroll_bar(box, n * row_h);
```

`scroll_visible` 的 `last` 包含在可见范围内，空列表返回 `first = 0`、`last = -1`。
手动绘制时需要自行管理裁剪和滚动条。可用 `ui.scroll_offset(box)` 读取同一份滚动偏移。

---

## 5. 裁剪

```cpp
ui.push_clip(box);
    // 这里的几何与文字都被限制在 box 内
ui.pop_clip();
```

裁剪对**文字也生效**（连同 `clip ∩ box` 一起裁），长英文串不会冲出面板。
这是踩过的坑：早期只裁几何，长串会横穿整个窗口。

`scroll()` 内部已经做了裁剪，不需要再包一层。

---

## 6. 布局组合示例

```cpp
void draw_settings(aino::Ui& ui, AppState& state, const aino::Rect& card) {
    ui.panel(card);
    auto column = ui.vbox(card, 14, 24);
    ui.heading("设置", column.next(34));
    ui.muted_text("通知将发送至下方邮箱", column.next(20));
    ui.input(&state.email, column.next(28));
    ui.separator(column.next(1));

    auto row = column.next(24);
    const auto toggle = row.cut_right(54);
    row.cut_right(16);
    ui.label("邮件通知", row);
    ui.toggle(&state.on, toggle);

    if (ui.button("保存", column.next(28))) {
        save(state);
    }
}
```

调用方从页面布局中分配 `card`，`AppState` 保存邮箱和开关状态。开关从行尾取出固定宽度，
标题使用留出间距后的剩余空间。完整设置页见[侧栏示例](../../examples/sidebar_demo.cpp)。

---

## 7. `split_pane` —— 可拖动的两栏

```cpp
// 在帧回调外保存分栏比例。
float ratio = 0.42f;

// 每帧根据当前比例绘制。
aino::Rect a, b;
ui.split_pane(&ratio, area, &a, &b, true, 0.2f);
ui.panel(a);
ui.panel(b);
```

`ratio` 是分隔线的位置（0..1），拖动时由库写回。`first` / `second` 是**算出来的两块矩形** ——
它不接管绘制，你想在里面放什么就放什么。

| 参数 | 含义 |
|---|---|
| `vertical` | true = 竖着分（左右两栏、分隔线竖直）；false = 上下两栏 |
| `min_ratio` | 两侧各自最少占比，默认 0.15。`ratio` 会被夹在 `[min_ratio, 1 - min_ratio]` |
| 返回 | 本帧 `ratio` 是否变了（拖动中每帧都可能 true） |

`Style().off()` 禁用分隔条，`Style().id(value)` 可为它指定稳定 ID。
用 Tab 聚焦后，方向键每次调整 1%，按住 Shift 调整 10%。Home 和 End 分别跳到允许的最小和最大比例。

两个矩形之间**让出了 7px 的缝**（`bar`），所以两块内容不会贴着分隔线。

分隔线宽 1，热区宽 7。鼠标移入时变成 `ResizeH` 或 `ResizeV` 光标。
