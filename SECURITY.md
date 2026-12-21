# Security and privacy

This preview is unsigned. Verify the SHA-256 digest against an independently trusted copy. A matching local hash only checks file consistency. Do not change Windows protection settings. No driver, game hook, downloaded code or administrator account is required for Island.

Report vulnerabilities privately through GitHub private vulnerability reporting once the owner enables it. Until then contact the maintainer privately. Do not post notification text, settings, device addresses or traces in issues.

## Data boundary

- Audio loopback reads the default endpoint mix when visualization is active. Samples remain in RAM. Disable visualization to stop capture.
- Toast history is held in memory. Filtered source names are persisted in the profile. The initial fetch may include previously delivered notifications.
- Process names, session statistics, diagnostic event codes and settings are local. File exports are unencrypted. CSV from a separate PresentMon process may include unrelated information. No automated telemetry upload exists.
- IPC is local and restricted by session and SID checks. This is not a defense against compromise of the same Windows account. [Server requirements](docs/API.md).
- Update and removal should be tested on a disposable account. Keep backups. Do not open untrusted INI or PresentMon data.

The owner must review permissions, binaries, history and test results before public distribution.
