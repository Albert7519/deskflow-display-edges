# Deskflow Edges

**0.3.0 · macOS source preview**　[中文](#中文) · [Build and setup](../docs/DisplayEdges.md#local-build) · [Report a problem](https://github.com/Albert7519/deskflow-display-edges/issues/new/choose)

Move the pointer to the same Windows PC from two different screens on your Mac. This independent fork of [Deskflow 1.27.0](https://github.com/deskflow/deskflow/tree/v1.27.0) supports a Mac with two extended displays and one remote computer. The Windows PC runs the regular Deskflow client.

![Dragging a display to give Windows the top two thirds of the main display’s right edge](../docs/arrange-displays.png)

*The dotted line previews the split. Arrows show where the pointer crosses between computers. The Windows tile represents its usable edges, so its size can differ from the physical screen.*

## Try an inside corner

1. [Build the Mac server](../docs/DisplayEdges.md#local-build), quit any other Deskflow server and pair one client over TLS. Verify fingerprints on both computers. macOS requests Accessibility access so the server can share keyboard and pointer input.
2. Select **Top right** for the layout above. Move right from the upper part of the main display to reach Windows. Move right lower down to stay on your Mac. You can also move up from the laptop to Windows and down to return.
3. Choose **Arrange** and drag a screen. Hold Option to move past snap points. **Done** temporarily changes your macOS display positions. Choose **Keep** within 15 seconds or the old positions return.

The other three corners work by the same principle. Select **Standard grid** to disable automatic routing. Saved display positions remain in macOS.

## What to test

- Try slow crossings and fast diagonals near the corner. Report the direction, the expected screen and where the pointer landed.
- Unplug and reconnect an external monitor. Automatic routing can fall back to one edge when the corner disappears.
- Look for stutter during continuous movement. The sender can replace a queued, unsent absolute position with the newest one. Clicks, keys, scrolling and relative movements retain their order. Network delay can still affect motion.

This preview targets one paired client. Multiple monitors on that client appear as one rectangle. It does not model enclosed gaps or arbitrary grids of remote computers. This repository provides source and local build instructions. Upstream installers do not contain these changes.

## 中文

**Deskflow Edges 0.3.0 是独立维护的源码预览版。** 适合一台接着外屏的 Mac 和一台运行原版 Deskflow 的 Windows 电脑。

按图中布局选择「右上方」。从主屏右侧的上段向右，或从 Mac 内屏向上，都能进入 Windows。主屏右侧下段仍通往 Mac 内屏。点击「调整布局…」后直接拖动屏幕，按住 Option 暂停吸附。点击「完成」会临时改变 macOS 的显示器排列，15 秒内未点「保留」就会恢复。

[本地编译与配置](../docs/DisplayEdges.md) · [反馈问题](https://github.com/Albert7519/deskflow-display-edges/issues/new/choose) · [参与开发](CONTRIBUTING.md)

## Origin and license

Based on [Deskflow](https://github.com/deskflow/deskflow) and the use case in [issue 6257](https://github.com/deskflow/deskflow/issues/6257). Thanks to the Deskflow, Barrier and Synergy contributors. This preview is maintained separately from upstream.

Changes by Albert7519 on 2026-12-27 include display routing, the drag editor, event queue handling, tests and local macOS packaging. The application is distributed under [GPL-2.0-only](../LICENSE) with the [OpenSSL exception](../LICENSES/LicenseRef-OpenSSL-Exception.txt). See [file-specific licenses](../REUSE.toml) and the SPDX headers.

[Routing algorithm](../src/lib/common/DisplayEdges.cpp) · [Round-trip tests](../src/unittests/server/RoutingTests.cpp) · [Contributing](CONTRIBUTING.md)
