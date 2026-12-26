# Deskflow Edges • macOS preview 0.3.0

This independent source preview is based on [Deskflow 1.27.0](https://github.com/deskflow/deskflow/tree/v1.27.0).
It addresses the two-computer corner layout in [issue 6257](https://github.com/deskflow/deskflow/issues/6257).
The macOS server uses the existing Deskflow protocol. No helper runs alongside the app.

## Quick start

1. Keep the original Deskflow app. Quit it fully before starting the Edges server. macOS may request Accessibility for the new application.
2. Pair one client in the normal server grid and verify fingerprints on both machines. Keep TLS enabled. The Edges profile is independent of the stock app.
3. Select the client's position above the diagram. For the diagram below, select **Top right**. The arrows show both paths to the same client. The seam between the two local screens belongs to macOS.
4. **Arrange** opens a draggable layout for two side-by-side displays. Choose **Done** to preview the change in macOS. Confirm within 15 seconds or the app restores the previous position. You can also use macOS Displays. Choose **Standard grid** to return to ordinary routing.

```text
┌────────────────┬─────────────┐
│                ↔   Client    │
│   Mac main     ├──────↕──────┤
│                │ Mac display │
└────────────────┘             │
                 └─────────────┘
```

## Arranging the screens

Drag a display vertically to set the shared edge. Drag the side column across the main display to change sides, or drag the upper display past the bottom of the main display to swap the stack. Hold Option to bypass snapping. Use arrow keys for fine adjustments, Shift for larger steps, Home for half and Escape to cancel a drag. The client tile is schematic. Only its overlap with the main display sets the active percentage. Positions are measured in logical display points.

在主窗口点「调整布局」，上下拖动屏幕调整分界。将侧边屏幕拖过主屏中心可以换边。向下拖过主屏底部可以交换上下位置。按住 Option 可暂停吸附，方向键可以微调。点「完成」后，系统会临时改变显示器排列。15 秒内点「保留」才会保存。切换角落时服务端会重新连接。选择「标准网格」可停用自动布局。退出新版再打开原版即可回退应用。已经保存的排列属于系统设置，需要另行恢复。

## Pointer latency

The packet filter hands small frames to the socket in one write. Only an immediately preceding unsent absolute pointer position may be superseded. Peeking at the queue seals those bytes for the transport, including partial writes and TLS retries. Clicks, scrolling, relative motion, keyboard events and screen transitions preserve order. No rate cap, sleep, or artificial smoothing is added. macOS also gets a per-socket responsive data hint where supported. The network may ignore the hint. The client and protocol stay unchanged.

## Routing

The core snapshots Core Graphics bounds in logical points at startup and after screen changes. It derives a vacant rectangle from the selected corner and builds two pairs of links in memory. Both the diagram and the router use the same geometry. The grid and external text files stay intact. Automatic routing takes precedence only for a host with exactly one configured peer.

A rightward crossing uses the rightmost display on the pointer's row. An upward crossing uses the topmost display in its column. Projecting just the crossing axis preserves positions along the shared edge. On return, the server maps the pointer onto the corresponding physical display with an inset. This avoids landing in empty space.

At the inner corner a sideways move along a shared local row stays local. If a diagonal move crosses two client edges in one event, the server chooses the connected side with the larger movement component. Ties favor the horizontal direction. The return stays on the last visible point along the chosen edge.

If no corner is available, a single built-in display uses its top or bottom edge. An external display uses its left or right edge. The two paths return when the layout permits. Clients with multiple displays still report a single rectangle. Enclosed holes, disjoint desktops, interleaved clients and arbitrary per-monitor grids are outside this preview. Display percentages refer to logical coordinates, not physical inches.

## Advanced manual links

Use Standard grid with an external config and set `useDisplayEdges = true` in its options. Example for a 1600 × 1200 screen at (0,0) and a 900 × 800 laptop at (1600,600), using previously paired names Host and Peer:

```ini
section: links
    Host:
        right(0,42.857143) = Peer
        up(64,100) = Peer
    Peer:
        left = Host(0,42.857143)
        down = Host(64,100)
end
section: options
    useDisplayEdges = true
end
```

Manual percentages are static. Recompute after changing geometry. Here the right link covers 600/1400 of the height. The upper link starts at 1600/2500 of the width.

## Local build

On an Apple Silicon Mac with the Xcode command line tools and Homebrew, clone this repository in a directory of your choice. If you have a source archive, extract it and skip the first two commands. Build from the directory that contains CMakeLists.txt. The script creates a new directory named `local-preview`. Use a fresh output directory if you build again.

```sh
git clone https://github.com/Albert7519/deskflow-display-edges.git
cd deskflow-display-edges
brew install cmake ninja qtbase qttools qttranslations qtsvg openssl@3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_INSTALLER=OFF \
  -DSKIP_BUILD_TESTS=ON -DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)"
cmake --build build -j 6
unset DESKFLOW_TEST_LIVE_KEYS
mkdir -p build/test-home/Deskflow
XDG_CONFIG_HOME="$PWD/build/test-home" XDG_STATE_HOME="$PWD/build/test-home" \
  ctest --test-dir build/src/unittests --output-on-failure
tools/package-display-edges.sh build local-preview
```

The package step checks linked libraries, pairing files and absolute paths from the build machine before signing. Use the app inside `local-preview` and leave your original Deskflow installation in place. Quit the original server before launching Edges. The bundle version identifies the Edges preview. The core version still follows upstream numbering.

macOS clipboard tests use fresh, uniquely named pasteboards. The modifier mapping test runs without typing. Three hardware key tests skip by default because they post key events to the foreground app. Only on a dedicated test desktop, run `DESKFLOW_TEST_LIVE_KEYS=1 build/src/unittests/platform/OSXKeyStateTests` to enable them.

The macOS app uses a local ad-hoc signature. Rebuilding can require renewed permission. Its default profile lives under `~/Library/Application Support/Deskflow Edges`. Never commit private configurations or TLS material. A public binary needs dependency license review and signing/notarization.

To check a packaged update while the current server keeps running, launch the candidate through macOS. This command reports the candidate’s Accessibility status without prompting, starting a server or changing permissions.

```sh
open -n -W --stdout "$PWD/access-check.log" "local-preview/Deskflow Edges.app" --args --check-accessibility
cat access-check.log
```

## Hardware checks before release

- Cross both seams at each end and midpoint, in both directions.
- Confirm the Mac-to-Mac seam stays local. Check dragging and clipboard transfer.
- Test unplug, reconnect, wake, rotation, a scale change, and rejection of a split change.
- Recheck ordinary grid mode, manual external files and more than one peer.
