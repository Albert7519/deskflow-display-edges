# Deskflow Edges

[0.4.0 · macOS preview](https://github.com/Albert7519/deskflow-display-edges/releases/tag/edges-0.4.0) · [English](#english) · [中文](#中文) · [Build from source / 源码构建](docs/DisplayEdges.md#local-build)

Share your Mac’s keyboard and mouse with Windows and Linux. Drag screens to match your desk. The pointer crosses wherever their edges touch.

用 Mac 的键鼠控制 Windows 和 Linux。按桌上的实际位置拖动屏幕，两块屏幕边缘贴合的部分就是鼠标的双向通道。

## Install with Homebrew · 安装

**Apple Silicon Mac** · [Homebrew](https://brew.sh/) · Xcode Command Line Tools

Homebrew builds the server on your Mac. 该命令会在 Mac 上编译并安装服务端。

```sh
brew install --formula albert7519/edges/deskflow-edges
```

Edges has a separate profile by default. Quit other Deskflow servers on this Mac, then test and launch Edges.

Edges 默认使用独立配置。退出这台 Mac 上的其他 Deskflow 服务端，再检查安装并启动。

```sh
brew test albert7519/edges/deskflow-edges
deskflow-edges
```

[Setup & updates](https://github.com/Albert7519/homebrew-edges#install-on-a-mac) · [安装、配对与更新](https://github.com/Albert7519/homebrew-edges#在-mac-上安装) · [Windows & Linux clients / 客户端](https://github.com/deskflow/deskflow/releases)

![Move right from the external display to Windows, then down to the MacBook display. 从外接显示器向右进入 Windows，再向下回到 Mac 内屏。](docs/arrange-displays.png)

## English

### Connect and arrange

1. Grant Edges **Accessibility** access. Add each computer to the Mac’s server grid using its exact name in the standard Deskflow client. Connect to the Mac’s LAN address and verify both TLS fingerprints.
2. Open **Arrange…** and drag screens together. Blue lines mark crossings. Drag a double arrow to move a boundary or a white handle to resize a remote mapping without changing its resolution.
3. Click **Done**. Confirm local display moves within 15 seconds. Remote-only edits leave Mac displays in place. Saving changes briefly restarts sharing.

Each remote computer appears as one desktop. In the [simulated five-screen layout](docs/multi-display.png), the upper part of the main display’s right edge leads to Windows and the lower part to Linux.

### Fixes and improvements

- **[Pointer latency](docs/DisplayEdges.md#pointer-latency)** — Edges reduces the backlog by keeping only the latest of consecutive unsent absolute positions. Clicks, scrolling and keystrokes stay in order. Small messages use one write. Edges marks traffic as interactive where macOS supports it.
- **macOS** — The pointer center check now uses both X and Y. ⌘Q quits the app even if closing the window hides it. Fixed clipboard resource leaks, including on setup failure.
- **Layout recovery** — The countdown updates live. Edges rechecks display positions before saving. If the screens change, it falls back to the standard grid until the layout matches again.
- **Packaging** — Source archives now include the README and contribution guide. The [packaging script](tools/package-display-edges.sh) rejects local build paths, pairing files and links to Homebrew libraries.

**Tests** cover [input ordering and queued positions](src/unittests/server/ClientProxyTests.cpp), [round trips](src/unittests/server/RoutingTests.cpp) and [dragging](src/unittests/gui/EdgePanelTests.cpp). macOS clipboard tests use isolated pasteboards. Tests that send real keystrokes are opt-in.

## 中文

### 连接与排列

1. 在 Mac「隐私与安全性 → 辅助功能」中允许 Edges 控制键鼠。将原版 Deskflow 客户端显示的计算机名称添加到服务端网格。客户端连接 Mac 的局域网地址，双方核对 TLS 指纹。
2. 打开「调整布局…」，拖动屏幕，让边缘贴合。蓝线标出鼠标通道。拖动双向箭头可以移动分界，白色角点可以缩放远端映射，远端分辨率保持不变。
3. 点「完成」。移动 Mac 显示器后有 15 秒确认时间。只调整远端映射时，Mac 屏幕位置保持不变。保存布局变更会短暂重启共享。

每台远端电脑显示为一个桌面。在[五屏模拟示例](docs/multi-display.png)中，从主屏右边缘上方进入 Windows，下方进入 Linux。

### 修复与优化

- **[鼠标延迟](docs/DisplayEdges.md#pointer-latency)**　合并队列中连续未发送的鼠标绝对坐标，减少积压，同时保留点击、滚动和按键顺序。小消息一次写入。系统支持时，应用会把连接标记为交互流量。
- **macOS**　判断鼠标是否居中时改为同时检查横、纵坐标。即使关闭窗口会隐藏应用，⌘Q 也能正常退出。修复剪贴板资源泄漏，包括初始化失败时的清理问题。
- **布局恢复**　确认倒计时实时刷新。保存前重新核对显示器位置。拔插或移动显示器后，若布局不匹配，应用会暂时切回标准网格。
- **打包**　源码包已补齐 README 和贡献指南。[打包脚本](tools/package-display-edges.sh)发现构建路径、配对文件或外部 Homebrew 库引用时会停止打包。

**自动化测试**覆盖[输入顺序与坐标合并](src/unittests/server/ClientProxyTests.cpp)、[跨屏往返](src/unittests/server/RoutingTests.cpp)和[布局拖动](src/unittests/gui/EdgePanelTests.cpp)。macOS 剪贴板测试使用独立剪贴板，真实按键测试默认关闭。

[Report an issue / 反馈问题](https://github.com/Albert7519/deskflow-display-edges/issues/new/choose) · [Contribute / 参与开发](CONTRIBUTING.md)

## Origin and license

An independent fork of [Deskflow 1.27.0](https://github.com/deskflow/deskflow/tree/v1.27.0) inspired by [issue #6257](https://github.com/deskflow/deskflow/issues/6257). Thanks to the Deskflow, Barrier and Synergy contributors.

本项目基于 Deskflow 1.27.0 独立维护，灵感来自上游的多屏布局讨论。感谢 Deskflow、Barrier 和 Synergy 的贡献者。

Changes by Albert7519 · 修改日期 2026-12-27

[GPL-2.0-only](LICENSE) · [OpenSSL exception / OpenSSL 例外](LICENSES/LicenseRef-OpenSSL-Exception.txt) · [File-specific licenses / 各文件许可](REUSE.toml)
