# Windows x64 build

Install Visual Studio 2022 Build Tools with Desktop development with C++, Windows 11 SDK, CMake 3.24 or newer and Inno Setup 6 including Russian.isl. Use a clean checkout and a PowerShell session allowed to run locally authored scripts.

```powershell
.\BuildRelease.ps1
.\BuildRelease.ps1 -Msix
```

VERSION drives CMake, Inno, package version and filenames. Release links the static MSVC runtime. The script runs both CTest executables before packaging. The unversioned installer and versioned copy in dist are identical. SHA256SUMS.txt names the versioned EXE only. Clean an old build by selecting a fresh checkout. Close Jarvis Island before replacing it.

## Optional signing and notification identity

CI builds are unsigned. For local EXE previews use -SelfSignedPreview -CertificateThumbprint with a local code signing certificate. This checks the signed PE digest and signer without granting trust. No keys are stored in this repository. An authorized publisher can use a trusted code signing certificate in the current user's store. Publisher must exactly match its subject.

```powershell
.\BuildRelease.ps1 -Msix -CertificateThumbprint $thumbprint -Publisher $subject
Get-AuthenticodeSignature .\dist\JarvisIsland.msix
```

Only after verifying a valid trusted signature, use `Add-AppxPackage -Path .\dist\JarvisIsland.msix` and launch the packaged app from Start. Close the other instance first. This separate full-trust desktop package declares globalMediaControl and userNotificationListener. Open Notifications and request access from the UI. Windows may deny access. Do not disable signature checks or change trust policy. Validate identity, consent, revocation and uninstall in an isolated Windows profile before release. EXE installation does not register MSIX.

References: [Microsoft notification listener](https://learn.microsoft.com/en-us/windows/apps/develop/notifications/app-notifications/notification-listener), [uap3 capability schema](https://learn.microsoft.com/en-us/uwp/schemas/appxpackage/uapmanifestschema/element-uap3-capability-manual), [WASAPI loopback](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording).

## Distribution

The workflow builds on Windows, checks version tags against VERSION and stages a review artifact. It has read-only repository permission. No automatic push or publication. For a stable release, complete the test matrix, review the exact tree, verify the installer hash, obtain owner confirmation, then tag the tested commit and attach the matching installer, checksum and release notes.

## Optional desktop tests

Configure a separate build directory from an interactive Windows desktop.

```powershell
cmake -S . -B build-probes -A x64 -DISLAND_PROBES=ON
cmake --build build-probes --config Release
Push-Location build-probes
.\Release\UiProbe.exe
.\Release\UiProbe.exe --media
.\Release\FrameProbe.exe
Pop-Location
```

The UI probe saves BMP frames under captures in its working directory. The media option reads the current session. Treat captures as private. The frame probe displays a simple DXGI window for 18 seconds. To compare overlay overhead, add FrameProbe.exe in Game profiles, run the probe with and without Island, verify that it has focus and repeat. VSync limits sensitivity. Neither probe ships in Setup.
