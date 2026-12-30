# aino 文档

从[快速开始](wiki/01-quickstart.md)构建[计数器](../examples/counter.cpp)，再看[布局](wiki/03-layout.md)中的纵向排列与等宽按钮。
完整 API 见 [Wiki 索引](wiki/README.md)。各平台的功能差异见[平台说明](wiki/14-platform-status.md)。

## 版本与发布说明

最新正式版为 [v0.5.8](releases/v0.5.8.md)。[aino.hpp](../aino.hpp) 和 CMake 包的版本均为 `0.5.8`。
头文件的内部修订号 `AINO_VERSION_REVISION` 在正式发布时归零。

历史版本包括 [v0.5.7](releases/v0.5.7.md)、[v0.5.6](releases/v0.5.6.md)、[Android 预览版 v0.5.6-android.1](releases/v0.5.6-android.1.md)
和 [v0.5.4 发布说明与接口迁移](releases/v0.5.4.md)。

## 文档目录

- [Wiki](wiki/README.md) 提供接入、组件 API、布局、主题、性能使用方法和当前平台限制，供应用开发者阅读。
- [工程审查](reviews/README.md) 保留带日期的工程审查、修复批次和验证证据，不作为当前 API 的权威说明。
- [设计研究](design/README.md) 记录架构决策、技术研究与移植方案；各文档单独说明实现状态。
- [macOS 视觉资料](macos27/README.md) 收录原始设计数据和当前实现的对应关系。

教程只维护仓库中的 Markdown。官网 Wiki 使用同一份 `wiki/` 文件；更新教程无需维护第二套网页正文。
阅读器位于 [site/](../site/)，本地预览和独立托管方法见 [网站说明](../site/README.md)。
构建与验收工具见 [tools/README.md](../tools/README.md)，开发约定见 [AGENTS.md](../AGENTS.md)。
