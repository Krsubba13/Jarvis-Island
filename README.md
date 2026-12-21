# Jarvis Island

[Русский](README.ru.md) · [Build](BUILD.md) · [Architecture](ARCHITECTURE.md) · [Test report](docs/REPORT.md)

Modern Liquid Glass-inspired dynamic island for Windows 11 with media controls, notifications, hardware monitoring, gaming overlay and Jarvis ecosystem integration.

**Preview, unsigned.** Native C++20 desktop application for x64. Free under MIT with no account, ads, subscription or Jarvis core dependency. No stable release yet.

![Live island transition](docs/motion.gif)

Hover to expand and move away to collapse. Pin the panel with the pin button. Right-click the panel or left-click the tray icon for Settings. General → Quit stops all workers. The clock page includes the alarm switch. Set its time on the Clock and alarms settings page.

![Windows media session](docs/music.png)
![System counters](docs/monitor.png)

- Direct2D, DirectWrite, DWM, per-monitor DPI and six screen anchors.
- Windows media sessions, transport, master volume and optional WASAPI loopback. Audio samples stay in memory.
- Clock, calendar, persisted countdown, daily or one-shot alarm, stopwatch.
- PDH and optional driver counters. [Game mode](docs/GAMING.md) reads an external PresentMon CSV. No game injection.
- [Display Control](https://github.com/Krsubba13/Jarvis-Display-Control) needs a future [JDC/1 server](docs/API.md). Notification access requires a signed identity package and Windows consent. The EXE installer alone does not provide that identity.

See [limitations](docs/LIMITATIONS.md) before installation. Do not rely on this preview for critical reminders.
