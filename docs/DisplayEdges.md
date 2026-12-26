# Deskflow Display Edges • macOS server preview

This independent development branch is based on [Deskflow 1.27.0](https://github.com/deskflow/deskflow/tree/v1.27.0).
It addresses one part of [issue 6257](https://github.com/deskflow/deskflow/issues/6257).
The server can switch at the exposed inner corner of an L-shaped desktop.
The client uses the existing protocol. This preview has no additional service.

## Example

The primary display and laptop belong to Host. Peer occupies the empty upper-right corner.

```text
  1600 points      900 points
┌───────────────┬─────────────┐
│               │    Peer     │  600
│    Host       │             │
│               ├─────────────┤
│               │   Host      │
└───────────────┤   laptop    │  800
                └─────────────┘
```

1. Pair the machines in Deskflow first. Keep TLS enabled. Save a copy of your working config.
2. In macOS Displays, arrange the 1600 × 1200 screen at (0,0) and the 900 × 800 laptop at (1600,600). Use logical points.
3. Replace Host and Peer with the exact computer names already known to the server. Select the following external configuration in Configure Server and restart the server.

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

The right link covers 600 / 1400 of the desktop height. The upper link starts at 1600 / 2500 of the width. Coordinates increase rightward and downward from the bounding box origin. Always configure a return path. For other geometries, recompute percentages using those dimensions. Revert by selecting your saved config and restoring the previous macOS arrangement.

## How it works

The server caches Core Graphics display bounds on configuration and display changes. For a rightward crossing, it locates the rightmost pixel on the current row. For an upward crossing it uses the topmost pixel in the current column. Only the crossing axis is projected onto the existing virtual border. The other coordinate still selects the configured link. On return, the server translates the overshoot back onto the destination monitor with a small inset. The two local displays retain their shared macOS seam.

This option defaults to off. Other server platforms and single-display servers retain standard routing. All remote displays belonging to one client still form one rectangle. Interior holes with a further display on the same scanline, arbitrary interleaving, double-tap timing at recessed edges and per-monitor corner locks are outside this preview. Geometry refreshes on hotplug but the percentage links are static. Review them after changing scale, docking or rotating. Start with switch delay and double tap off.

## Local build on Apple Silicon

Install Apple command line tools first. Run from the repository root.

```sh
brew install cmake ninja qtbase qttools qttranslations qtsvg openssl@3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_INSTALLER=OFF \
  -DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)"
mkdir -p build/test-home/Deskflow
XDG_CONFIG_HOME="$PWD/build/test-home" XDG_STATE_HOME="$PWD/build/test-home" cmake --build build -j 6
tools/package-display-edges.sh build local-preview
```

The macOS package uses a local ad-hoc signature. It is intended for local testing. Quit the regular app before opening the preview. Both apps use the same profile by default. macOS may require Accessibility permission for the new binary. Preserve your working app for rollback. Before distribution, review dependency licensing, sign and notarize, and record hardware results.

## Hardware acceptance checklist

- [ ] Host upper-right edge → Peer left edge, then reverse. Check near both ends and the midpoint.
- [ ] Laptop top → Peer bottom, then reverse. Check that return never drops into empty space.
- [ ] Cross the shared Host/laptop seam both ways without visiting Peer.
- [ ] Check drag, clipboard, reconnect, sleep, hotplug and scaling changes.
- [ ] Retest a rectangular layout with the setting disabled.

Automated geometry and config tests do not establish end-to-end pointer behavior on physical devices.
