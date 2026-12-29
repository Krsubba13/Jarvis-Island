# Jarvis Island v1

The C++ namespace `island::v1` contains internal source interfaces. Snapshot is copied under a mutex. No binary plugin ABI, HTTP server or public command listener is shipped. A future Jarvis adapter should consume that snapshot and post commands to the UI thread. Do not export notification contents by default.

## Display Control JDC/1

Display Control 1.1.2 accepts `JDC/1<TAB>SCAN` followed by LF. The reply acknowledges a request to open the unified LG webOS and Google TV scan panel. Read subsequent snapshots with LIST. Pairing codes and credentials stay in Display Control. Treat device IDs as opaque and refresh the list after upgrading.

Local protocol implemented in a separate Display Control change. The Island client contacts `\\.\pipe\Jarvis.DisplayControl.v1` only with Devices open. The server was added locally in Display Control commit c8cbb94. Public availability is not implied. Server requirements include a DACL granting only the current user, PIPE_REJECT_REMOTE_CLIENTS, FILE_FLAG_FIRST_PIPE_INSTANCE, message mode and verification of client SID and session. The client verifies server process SID and session, limits responses to 16 KiB, uses identification-level security and cancels pending operations after 400 ms. A same-user process can impersonate the server. No pairing secret or network address is transmitted.

Each connection carries one UTF-16LE message in each direction without BOM or NUL. TAB separates fields. LF ends lines. Send `JDC/1<TAB>LIST` or `JDC/1<TAB>SET<TAB>id<TAB>key<TAB>value`. Keys are brightness and volume (0–100), mute (0 or 1), input (advertised identifier). Success starts with `JDC/1<TAB>OK`, followed by a snapshot of devices, one per line. Fields are id, label, online, brightness, volume, mute, input, then supported inputs. Use a dash for unavailable values. IDs use 1–64 ASCII letters, digits, dot, underscore or hyphen. Reject embedded control characters, unknown fields and unsupported operations. SET acknowledges enqueueing. The next LIST reports the state after device processing. No retry of SET on failure.

## PresentMon fallback

When enabled, native DXGI ETW takes precedence after the first valid batch. Disable it in Game mode before starting a new session to use only external CSV.

Read [PresentMon console reference](https://github.com/GameTechDev/PresentMon/blob/main/README-ConsoleApplication.md). Supply your own console binary. From PowerShell with a game PID in `$gameId`, start a new capture before switching to the game.

```powershell
& .\PresentMon.exe --process_id $gameId --v1_metrics --output_file "$env:LOCALAPPDATA\JarvisIsland\present.csv"
```

The app reads new complete lines after opening the file. Fields ProcessID and MsBetweenPresents are required. The first matching SwapChainAddress is retained. Use a fresh file for each run. CSV quoting, delayed buffering, exclusive file locks, multiple swapchains and ETW permission denial can affect results. Stop PresentMon separately and remove its CSV when done. Island never elevates privileges or attaches to the game.
