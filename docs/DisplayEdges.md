# Deskflow Edges • macOS preview 0.4.0

This independent source preview is based on [Deskflow 1.27.0](https://github.com/deskflow/deskflow/tree/v1.27.0).
It addresses the two-computer corner layout in [issue 6257](https://github.com/deskflow/deskflow/issues/6257).
The macOS server uses the existing Deskflow protocol. No helper runs alongside the app.

## Quick start

1. Keep the original app, but quit it before launching Edges. Approve Accessibility only for a build you trust. The Edges configuration is separate.
2. Configure the clients in the normal server grid. Keep TLS on and verify both fingerprints. The server reads the names configured in the GUI.
3. Select **Arrange**. Drag each screen independently. A local tile represents one Mac display in logical points. A remote tile maps to its client's full reported desktop, even when the computer has several monitors. The white handles change the mapping size without changing resolution.
4. The blue segments are shared edges between computers. Drag an arrow to move a boundary. Hold Option to bypass snapping. Arrow keys adjust a selected tile by one point and Shift increases the step to ten. Escape cancels the current drag. Undo, redo and reset operate on the draft. Use zoom to make space.
5. A red overlay marks overlap. Make sure Mac displays remain connected to each other and every remote has a path back. A corner alone is insufficient. Done stays disabled until the geometry is valid.
6. Choose **Done** to save. If local displays moved, confirm within 15 seconds. When only remote rectangles changed, macOS display positions remain untouched. Saving a changed map restarts the running server. Revisit **Free layout** to reuse a saved map when the screens match again.

点「调整布局…」后直接拖动任意屏幕。白色角点可调整远端映射大小，双向箭头可拖动分界。仅修改远端映射时直接保存，调整本地显示器位置时需在 15 秒内确认。红色表示有重叠。请让本机显示器彼此相连，所有远端屏幕也都要能沿相邻屏幕回到本机。可通过「标准网格」恢复普通路由。已经确认的本机位置仍由 macOS 保留。

## Pointer latency

The packet filter hands small frames to the socket in one write. Only an immediately preceding unsent absolute pointer position may be superseded. Peeking at the queue seals those bytes for the transport, including partial writes and TLS retries. Clicks, scrolling, relative motion, keyboard events and screen transitions preserve order. No rate cap, sleep, or artificial smoothing is added. macOS also gets a per-socket responsive data hint where supported. The network may ignore the hint. The client and protocol stay unchanged.

## Routing

Free layout finds the intersection of each pair of touching sides in logical points. The intervals include the first point and exclude the last. The server caches the resulting directed contacts. Local-to-local transitions stay with macOS. When the pointer leaves a shared segment, the server maps its position onto the destination display, scales it to the remote resolution as needed and uses an inset on return to avoid bouncing back. Remote-to-remote paths are allowed. An offline intermediate computer can break a chain, in which case the server returns control to the Mac.

The original corner presets remain available with one client. They derive a vacant rectangle from Core Graphics and can fall back to one edge if the laptop is docked. Select **Standard grid** to use the ordinary configured links. Free layout requires matching local rectangles and configured peer names. A mismatch falls back to the standard grid without overwriting the saved map.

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
