# Deskflow Edges

**0.4.0 · macOS source preview**　[中文](#中文) · [Build and setup](docs/DisplayEdges.md#local-build) · [Report a problem](https://github.com/Albert7519/deskflow-display-edges/issues/new/choose)

Arrange the screens on your desk across computers. Drag a remote desktop next to a Mac display and the part they share becomes a two-way crossing. One edge can lead to several computers, and two edges can lead to the same computer.

**Independent source preview** based on [Deskflow 1.27.0](https://github.com/deskflow/deskflow/tree/v1.27.0). Build the macOS server here. Use the regular Deskflow client on the other computers.

![A simulated five-display desk with a portrait display, two more Mac screens and two remote desktops](docs/multi-display.png)

*Five-screen example from the Qt tests. The arrows show three crossings. From the middle display, moving right near the top goes to Windows. Farther down, the same gesture goes to Linux.*

## Try it

1. [Build the Mac server](docs/DisplayEdges.md#local-build), quit other Deskflow servers and configure your clients. Verify TLS fingerprints on both sides. macOS requests Accessibility to share keyboard and pointer input.
2. Choose **Arrange**. Drag a screen, pull the white handles to resize a remote mapping, or drag a double arrow to shift a shared boundary. Use **Row** or **Column** as an optional starting point. You can rearrange each screen afterward.
3. Choose **Done**. Remote-only changes are saved immediately. Changes to local display positions get a 15-second confirmation. The server restarts to apply new routes.

![Dragging the shared border between a remote desktop and a laptop](docs/arrange-displays.png)

## Scope of this preview

Each remote computer reports one desktop rectangle, including when it has multiple monitors. Mac screens use extended mode. They must remain connected to each other and all computers must share an edge with a path back to the Mac. A single point of contact does not count. If the monitor geometry or configured clients change, the server temporarily uses its standard grid until the layout matches again or you arrange it anew.

The free layout has automated tests for multiple computers, offline clients, diagonal movement, partial edges and return paths. The five-screen example uses simulated endpoints. Feedback on physical setups is welcome. Upstream installers do not include these changes.

## 中文

**Deskflow Edges 0.4.0 是独立维护的源码预览版。** 在 Mac 上运行服务端，其他电脑继续用原版 Deskflow 客户端。

打开「调整布局…」，把屏幕拖到实际位置。两块屏幕贴合的部分就是鼠标通道。拖动白色角点可以调整远端屏幕的映射大小，拖动双向箭头可以移动分界。移动远端屏幕不会修改 Windows 分辨率。调整 Mac 的本地屏幕位置后，需要在 15 秒内确认保留。

[本地编译与配置](docs/DisplayEdges.md) · [反馈问题](https://github.com/Albert7519/deskflow-display-edges/issues/new/choose) · [参与开发](CONTRIBUTING.md)

## Origin and license

Based on [Deskflow](https://github.com/deskflow/deskflow) and the use case in [issue 6257](https://github.com/deskflow/deskflow/issues/6257). Thanks to the Deskflow, Barrier and Synergy contributors. This preview is maintained separately from upstream.

Changes by Albert7519 on 2026-12-27 include display routing, the drag editor, event queue handling, tests and local macOS packaging. The application is distributed under [GPL-2.0-only](LICENSE) with the [OpenSSL exception](LICENSES/LicenseRef-OpenSSL-Exception.txt). See [file-specific licenses](REUSE.toml) and the SPDX headers.

[Routing algorithm](src/lib/common/DisplayEdges.cpp) · [Round-trip tests](src/unittests/server/RoutingTests.cpp) · [Contributing](CONTRIBUTING.md)
