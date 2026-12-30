# 11 · 动画与变换

动画由目标值驱动，变换只影响绘制。第 4、5 节演示平移、缩放与旋转，
裁剪示例见 [09 基础图元与度量](09-primitives.md#7-裁剪与变换)。

## 1. 重绘约定

`tween/tween_color/fade` 只在过渡未完成时请求下一帧，完成后停止。
`smooth` 是纯函数，不注册状态，也不请求重绘。
画廊加载预览只在悬停时动；函数示例的播放由用户显式控制。

内置控件的 hover、按下及选中状态按指数曲线逼近，并在收敛后停止请求帧。
空闲后的较大帧间隔不会直接完成刚发生的交互过渡；无需为保留动画而持续刷新窗口。

`Ui::repaint()` 为私有接口，应用不能直接调用。帧回调内的普通重绘请求会被拒绝，
自定义动画必须使用专用入口：

```cpp
if (hovered && running) {
    phase += ui.frame_dt();
    ui.request_animation_frame();
}
```

`request_animation_frame()` 只申请一个后续帧。多个控件的请求不会互相取消。
自绘动画只在可见且需要推进时申请下一帧。帧外、测量期间或没有窗口回调时返回 `false`。

要在一段时间后更新静态内容，可在帧内调用 `ui.request_frame_in(seconds)`。
多个请求取最早期限，时间限制在 0 至 86400 秒。中途绘制新帧时需重新登记剩余时间。
真实倒计时应使用 `std::chrono::steady_clock`，示例见 [08 轻提示](08-overlays.md#4-toast)。

`set_animating(true)` 是窗口级持续动画开关，适用于显式播放与性能测量，
必须在停止时调用 `set_animating(false)`；测量期间不改变此开关。
主线程帧外更新使用 `request_next_frame()` 或 `win.request_repaint()`；
后台数据更新后使用 `win.wake()`，共享状态由应用同步。`wake()` 只通知事件/管道，
不调用 Xlib；只有应用自己跨线程调用 Xlib 时才需要相应的 Xlib 线程初始化。

## 2. 缓动函数

```cpp
using Easing = float (*)(float);   // 输入 0..1，输出 0..1（可以过冲）
```

| 函数 | 形状 | 适合 |
|---|---|---|
| `easing::linear` | 直线 | 进度条、滚动惯性 |
| `easing::out_cubic` | 快起慢收（默认） | 绝大多数 UI 过渡 |
| `easing::out_quint` | 更急的收尾 | 强调"到位"的数值变化 |
| `easing::in_out_cubic` | 两头慢中间快 | 位置移动（滑入/滑出） |
| `easing::out_expo` | 几乎瞬间到位 | 弹出菜单、轻提示 |
| `easing::out_back` | 轻微过冲再回落 | "弹一下"的强调动效 |

端点都精确：`e(0)==0`、`e(1)==1`（`out_back` 的过冲只发生在中间）。

---

## 3. `tween` —— 补间

```cpp
float t = ui.tween(id, open ? 1.0f : 0.0f, 0.24f, aino::easing::out_cubic);
auto track = column.hbox(3);
ui.fill_rect(track.next_frac(t), ui.theme().tint, 1.5f);
```

| 参数 | 说明 |
|---|---|
| `id` | 使用稳定的 `uint64_t`，在同一状态作用域内为每条动画分配不同的 ID。避免用随滚动变化的屏幕坐标生成 ID |
| `target` | 目标值。**和上帧不同就从当前显示值重新起跑**（不会跳） |
| `duration` | 秒。0.15~0.3 是 UI 的舒适区，>0.5 会显得迟钝 |
| `e` | 缓动函数 |

行为细节：

- **第一次调用直接返回 target**（不做"从 0 开始"的进场动画，避免首帧闪一下）。
- 目标中途改变（比如手抖点了两次），会以**当前显示值**为新起点重新计时。
- 空闲后改变目标时，不把此前的等待时间算作新补间已经运行的时间；后续帧按正常步长推进。
- 到达目标后**不再请求重绘** —— 这是"空闲 0%"的关键，`bigfeat_probe` 里有断言。

### 颜色：`tween_color`

```cpp
aino::Color bg = ui.tween_color(id, hover ? ui.theme().fill3 : ui.theme().window_bg, 0.18f);
```

一个进度驱动四个通道（不是 4 个独立 tween），所以插值路径是直线，中途不发脏。

### 显隐：`fade`

```cpp
const float a = ui.fade(id, visible, 0.18f);
if (a > 0.01f) {
    aino::Transform tint;
    tint.translate = aino::Vec2(0.0f, 8.0f * (1.0f - a));     // 从下方 8px 升上来
    ui.push_transform(tint);
    aino::Style panel;
    panel.background(ui.theme().card_bg.scaled_alpha(a));
    ui.panel(box, panel);
    ui.pop_transform();
}
```

`fade` 只返回 0..1，不自动修改图元或组件。需要淡入时，将结果乘到目标颜色的 alpha 上，
例如 `ui.draw_text(text, box, ui.theme().label.scaled_alpha(a))`。
`Style` 中 alpha=0 被视为未设置，完全隐藏时应跳过组件绘制。

### `smooth` —— 没有终点的跟随

```cpp
// 鼠标跟随：60fps 和 30fps 落到同一个位置（指数逼近，和帧率无关）
x = ui.smooth(x, ui.input().mouse.x, 14.0f);
```

`smooth` 是**纯函数**，不注册状态、不请求重绘。它适合"目标每帧都在变"的场景；
有明确终点的过渡请用 `tween`（`smooth` 永远逼近不到 100%，`tween` 会精确落地）。

---

## 4. `Transform` —— 仿射变换

```cpp
struct Transform {
    Vec2  translate{0.0f, 0.0f};   // 逻辑单位的平移
    float scale = 1.0f;            // 缩放（绕 origin）
    float rotate = 0.0f;           // 度，顺时针为正（屏幕坐标）
    Vec2  origin{0.0f, 0.0f};      // 缩放/旋转的中心（逻辑坐标）
};
```

以 `origin` 为中心进行缩放与旋转，再平移，公式为
`p' = translate + origin + rotate * scale * (p - origin)`。

```cpp
aino::Transform t;
t.rotate = -6.0f;
t.scale  = 1.08f;
t.origin = aino::Vec2(card.cx(), card.cy());
ui.push_transform(t);
    ui.panel(card, aino::Style().background(ui.theme().card_bg));
    ui.label("悬停放大并轻微倾斜", card, aino::Style().center());
ui.pop_transform();
```

### 它只影响绘制，不影响布局与命中

`push_transform` 期间画的几何和文字都被映射过，但：

| 层 | 是否受变换影响 |
|---|---|
| 组件绘制的像素 | 由图元及平台后端决定，见下表 |
| 布局坐标（`Stack` 切出来的 `Rect`） | ❌ 不变，还是逻辑坐标 |
| 命中判定（`contains` / `hovered`） | ❌ 不变 |

这就是 CSS `transform` 的语义：**"看起来变了"和"点得到"是两件事**。
好处是动画期间布局不抖、命中不飘；代价是旋转后的控件点选区域不会跟着转
（要转就把命中判定自己算一遍，或者用旋转后的多边形做 `contains`）。

### 支持范围

| 图元 | 无旋转（平移/缩放） | 有旋转 |
|---|---|---|
| `fill_rect` / `stroke_rect` | 精确（走原来的专用光栅器） | 多边形近似（每角 5 段圆弧，`raster_poly` 抗锯齿） |
| `fill_polygon` | 精确（顶点映射） | 精确（顶点映射） |
| `fill_circle` | 精确 | 精确（圆旋转不变，半径按缩放走） |
| `draw_line` | 精确 | 精确（端点映射，宽度按缩放） |
| `draw_text` | 字号随 scale 改变 | Windows 的 DirectWrite 与 GDI 支持旋转，其他后端仅变换文字位置 |
| `backdrop_blur` | 在变换后的区域采样 | 跳过背景模糊 |
| `drop_shadow` | 精确 | 用**包围盒**（阴影不跟着转，但不会消失） |
| `push_clip` | 精确 | 用**包围盒**（轴对齐的裁剪区表达不了旋转矩形） |

缩放时按目标字号重新栅格化文字。嵌套变换的矩阵为 `父矩阵 × 子矩阵`，
即局部点先经过子变换，再经过父变换。旋转下的裁剪区用轴对齐包围盒表示。

### 一层 push 就够的场景

```cpp
// 只读装饰的平移；Transform 不会同步修改控件命中区域。
aino::Transform slide;
slide.translate = aino::Vec2(-280.0f * (1.0f - t), 0.0f);
ui.push_transform(slide);
drawer(ui, box);
ui.pop_transform();
```

---

## 5. 悬停时放大并旋转卡片

```cpp
bool hovered = ui.hovered(box);
const float h = ui.tween(id_dyn, hovered ? 1.0f : 0.0f, 0.16f);   // 悬停插值

aino::Transform t;
t.scale  = 1.0f + 0.03f * h;
t.rotate = -1.5f * h;
t.origin = aino::Vec2(box.cx(), box.cy());
ui.push_transform(t);
    ui.panel(box, aino::Style().background(ui.theme().card_bg));
    ui.label("卡片", box, aino::Style().center());
ui.pop_transform();
```

悬停时只有 0.16 秒在重绘，鼠标移开再落回 0 帧 —— 和整个库的模型一致。

---

## 6. 过渡与重绘成本（历史测量）

`tween` 和 `tween_color` 在过渡期间请求下一帧，达到目标后停止。
对于自绘动画，只在还要继续播放时调用 `ui.request_animation_frame()`。
下表保留旧版示例中的观测值，实际帧数取决于显示器、调度与绘制耗时。

| 形态 | 帧数 | 渲染耗时 | 之后 |
|---|---|---|---|
| 一次跳变（直接给终值） | 1 帧（输入帧） | ≈ 6.5 ms | 0 |
| 有终点的插值（150~250ms） | 约 6~12 帧 | 40~80 ms 摊在 0.2 s 内 | **归 0** |
| 永不收敛的循环动画 | 无限 | 每帧 6.5 ms × 帧率 | 持续重绘 |

### 该怎么选

| 场景 | 建议 |
|---|---|
| 页面切换、展开/折叠、弹窗进出 | 插值，150~250 ms，一次就停 |
| 按压反馈（`press_scale`） | `scale_on_press` 调整按钮按下时的比例，默认 1 表示不缩放 |
| hover 变色/位移 | 保持过渡简短，达到目标值后停止续帧 |
| 装饰性常驻动画（呼吸、跑马灯） | 不要做。`skeleton` 已经因此改成默认静态 |
| 加载指示（spinner） | 只在"确实在加载"时出现，加载完立刻消失 |

### 设置动画帧率上限

`cfg.anim_fps` 默认值为 0，表示跟随显示器刷新率。显式设置正值或调用
`win.set_anim_fps(fps)` 时，同时设置动画和指针移动的目标帧率，范围为 1 至 240。
要单独设置指针移动的目标帧率，可在之后调用 `win.set_move_fps(fps)`。
运行时两个方法都会把 0 限制到 1。要沿用显示器刷新率，保留配置默认值并省略这两个调用。
窗口仍按需绘制，静止时不会因为设置帧率而持续刷新；手动 `render()` 不受此上限限制。

---

## 7. 别这么做

| 反模式 | 为什么 |
|---|---|
| 用 `ui.time()` 算所有动画 | 全局时钟相位无法"从这里开始"；改用 `tween` 或局部相位 |
| 在帧回调中反复申请通用重绘 | 通用入口不对应用公开；连续动画必须显式启停 |
| 用 `smooth` 做有终点的位移 | 永远差最后一点点，永远不会停 |
| 对 `box` 做旋转却按原矩形做命中 | 视觉和点击区域会分离（这是 `Transform` 的设计取舍，不是 bug） |
| 用 `Transform` 替代布局 | 它不改布局，父子间距不会跟着缩放 |

---

## 8. 发布时的检查

[bigfeat_probe.cpp](../../tools/probe/bigfeat_probe.cpp) 覆盖折行缓存、滚动、撤销、补间与变换。

变换部分的断言是**像素级**的：平移后落位精确、2 倍缩放尺寸翻倍且中心不动、
旋转 90° 宽高互换（矩形与文字各一组）、旋转 30° 的圆角矩形内部实心且面积不变、
嵌套按父→子复合、`pop` 之后逐像素复原。
