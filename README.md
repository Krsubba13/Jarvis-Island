# Jarvis Island

[Русский](README.ru.md) · [Build](BUILD.md) · [Architecture](ARCHITECTURE.md) · [Test report](docs/REPORT.md)

[Windows 11 x64 preview 0.5.8](https://github.com/Krsubba13/Jarvis-Island/releases/tag/v0.5.8) uses a self-signed Jarvis certificate and a DigiCert timestamp. Windows can warn about an unknown publisher. Do not install the certificate as a trusted root. CI artifacts are unsigned.

SHA-256 (Jarvis) `8EC27BEAC15BB01113CB67DA022B5768941F17DC8780771B42B7294F3C7EADBA`

Modern Liquid Glass-inspired dynamic island for Windows 11 with media controls, notifications, hardware monitoring, gaming overlay and Jarvis ecosystem integration.

**0.5.8 Preview, self-signed.** Native C++20 desktop application for x64. Free under MIT with no account, ads, subscription or Jarvis core dependency. No stable release yet.

Select **Scan TVs** on Display or under Settings → Devices with Jarvis Display Control 1.1.2 running and connected. Select a TV if several are found. Discovery covers LG webOS (SSDP) and Google TV. Approve LG pairing on the TV. For Google TV, enter the screen code in Display Control. The **По IP** button on the search card in Display Control opens manual setup for either platform.

![Live island transition](docs/native-motion.gif)

The isolated local copy `JarvisIsland_Preview.exe` respects the saved pin setting and uses `%LOCALAPPDATA%\JarvisIslandPreview` while it keeps this filename. Close any running instance first. The installer and the ordinary executable retain the original profile. New profiles use OLED Black and Neon. Settings scroll within the island. Click a selector to open the list, then use the wheel or arrow buttons. Photos last until exit. Favorites are saved to favorites.tsv in the application profile.

The Home header includes a system microphone mute toggle and a region capture button. Mute applies to the default Windows input endpoint. Drag to copy a rectangle to the clipboard. Escape or right-click cancels. The island hides during selection.

Under Settings → Island width, choose separate widths for the clock, music capsule and expanded window in device-independent pixels. Opening and closing provides independent delays and speeds, hover toggles and a preview. Additional widgets extend the capsule. For narrow panels the content scales down uniformly. Wide panels use centered content.

Idle mode shows the clock. Enable the network indicator in Network settings, with a threshold of zero for continuous display. During playback the cover, title and one live visualizer appear to the left of the clock. Drag the scroll thumb in settings, dropdowns and track lists.

For the Russian desktop Yandex Music client, exit the client from its tray and launch it via Settings → Music → Yandex Music. The accessibility flag applies to this process only. The list button opens the client's queue, and the heart targets the account. Repeat and shuffle require corresponding player buttons. My Wave may omit these. The client may briefly appear when minimized. Click the cover for other sources.

Open Tracks to select a Windows session or load up to 128 local audio files. Select a local track to start playback. Shuffle and repeat for external apps depend on their transport controls. External queues and account likes are unavailable over GSMTC. Hover over the speaker and drag to adjust volume. The slider closes on pointer exit.

Settings now include individual island icons, fixed MB/s or KB/s, automatic network units and an option to follow Windows Do Not Disturb. Open Windows notification settings to change the system state.

Hover to expand and move away to collapse. Pin the panel with the pin button. Right-click the panel or left-click the tray icon for Settings. Right-click the tray icon to open, hide, toggle game mode, restart or quit. Closing Settings leaves the island running. Launch with --home or --player to pin an expanded view. The clock page includes the alarm switch. Set its time on the Clock and alarms settings page.

Drag the compact island or the top grip to reposition it. Drop within 30 logical pixels of either side for a slim handle. Hover to reopen. The dashboard shows playback when a session is available. Scroll to adjust the default output volume and open the volume slider and click its speaker to mute. Quick timers support pause and resume. Quiet mode suppresses Island notification popups for 15, 30 or 60 minutes or indefinitely. Daily counters are local and disabled by default.

![Game preferences](docs/native-game.png)
![System counters](docs/native-system.png)

- Direct2D, DirectWrite, DWM, per-monitor DPI and eight screen anchors. Music, timer, network and game blocks expand separately.
- Windows media sessions, transport, master volume and optional WASAPI loopback. Audio samples stay in memory.
- Clock, calendar, persisted countdown, daily or one-shot alarm, stopwatch.
- PDH and optional driver counters. [Game mode](docs/GAMING.md) uses PID-filtered DXGI ETW with a PresentMon CSV fallback. No game injection.
- [Display Control](https://github.com/Krsubba13/Jarvis-Display-Control) requires the separate [JDC/1 server](docs/API.md) build. Notification access requires a signed identity package and Windows consent. The EXE installer alone does not provide that identity.

See [limitations](docs/LIMITATIONS.md) before installation. Do not rely on this preview for critical reminders.
