# Changes

## 0.5.8 — preview

- New Windows 11 icons for the app, tray and installer. Self-signed SHA-256 Authenticode release with RFC 3161 timestamps. GitHub Actions builds remain unsigned.

## 0.5.7 — unsigned preview

- Isolate hover animations by settings section and add a pointer highlight switch. Use in-panel frosted shading instead of the rectangular DWM backdrop.
- Add Radar, Orbit and Sparks event styles, simplify Home, align the game card and label network history. Network controls live in Settings.

## 0.5.6 — local preview

- Keep the extra centimetre for the clock alone. Restore the configured music width and the previous widths of other widgets.
- Smooth wheel scrolling in settings and option lists. Use a Direct2D mask for the outer curve and include drawing time in frame scheduling.

## 0.5.5 — local preview

- Widen the closed horizontal island by approximately one centimetre using monitor density. Label the shared LG and Google TV scan command.

## 0.5.4 — local preview

- Start Google TV discovery in Display Control 1.1.1 from Display or Devices.
- Wake the bridge on demand, coalesce queued slider changes and refresh reported values after commands. Keep selection by device ID.

## 0.5.3 — local preview

- Keep the Win32 window and Direct2D render target at a fixed size during transitions. Animate the visible region with a stable center.
- Limit the first animation step after idle and avoid hover cycles under a stationary pointer.

## 0.5.2 — local preview

- Removed window overshoot and bounce controls. Kept independent opening and closing speeds.
- Added animated default microphone mute and rectangle capture on Home.

## 0.5.1 — local preview

- Separate clock, music and expanded widths with DPI-aware pointer input.
- Independent opening and closing speeds, delays and bounce, hover controls and in-place preview.

## 0.5.0 — local preview

- Clock-only idle capsule, optional throughput and one music visualizer to the left of the clock.
- Desktop Yandex Music controls via UI Automation. See README for setup and limitations.
- Draggable scrollbars, seek preview and sliders with pointer capture.

## 0.4.1 — local preview

- Hover volume control with pointer capture and coalesced endpoint writes. Removed navigation tooltips.
- Windows session list, local playback queue, persistent favorites, repeat and shuffle feedback.
- Fixed network speed units and per-icon visibility. Follow Windows notification mode where available.

## 0.4.0 — local preview

- Native 422 DIP panel with scrollable preferences, integrated media controls and a separate network view.
- OLED Black and Neon defaults, per-theme event styles, Core Audio and input language feedback, session-only WIC backgrounds.
- Ten clock faces, 36 font choices, nine meter styles and four countdown presets with second adjustment.
- Configurable game strip, break reminders, individual device sliders and JDC/1 reconnect.
- Separate local profile for the executable named JarvisIsland_Preview.exe.

## 0.3.0 — local preview

- New dashboard with transport controls, clock and resource rings, navigation tiles and tools.
- Drag to six anchors or two side handles. Per-game placement includes edge mode.
- Circular countdown, pause and resume, quick durations, local quiet intervals and opt-in daily totals.
- System volume wheel and mute. Expanded UI probe for docking, timer and quiet mode.

## 0.2.0 — local preview

- New Graphite capsule, independent animated activity blocks, home view, calendar, device controls and a persistent navigation row.
- Event-driven GSMTC selection, queued commands, shared track state and paused playback retention.
- IP Helper interface selection and directional rate graphs. Optional CPU Package readings from an existing WMI provider.
- Native DXGI timing, profile controls and frame probe. Added the matching server separately in Display Control.
- Tray restart and exit, Explorer recovery, bounded WinRT waits, verified setup payload and restoration on failed replacement.
- Unsigned. See [measurements and remaining checks](docs/REPORT.md).

## 0.1.0 — local preview

- Native x64 island, animated hover, glass rendering, bilingual settings, tray and shortcuts.
- Windows media integration, WASAPI visualization, calendar and clocks.
- Performance counters, optional AMD and NVIDIA sensors, game foreground profiles and PresentMon CSV reader.
- Experimental consent-based notification listener and JDC/1 client.
- Inno Setup packaging, optional identity package, checksums and test workflow.

Unsigned. Public release and stable qualification pending. See [known limitations](docs/LIMITATIONS.md).
