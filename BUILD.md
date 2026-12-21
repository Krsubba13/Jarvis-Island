# Windows x64 build

Install Visual Studio 2022 Build Tools with Desktop development with C++, Windows 11 SDK, CMake 3.24 or newer and Inno Setup 6 including Russian.isl. Use a clean checkout and a PowerShell session allowed to run locally authored scripts.

```powershell
.\BuildRelease.ps1
.\BuildRelease.ps1 -Msix
```

VERSION drives CMake, Inno, package version and filenames. Release links the static MSVC runtime. The script runs both CTest executables before packaging. The unversioned installer and versioned copy in dist are identical. SHA256SUMS.txt names the versioned EXE only. Clean an old build by selecting a fresh checkout. Close Jarvis Island before replacing it.

## Optional signing and notification identity

The preview is **unsigned**. No keys are stored in this repository. An authorized publisher can use a trusted code signing certificate in the current user's store. Publisher must exactly match its subject.

```powershell
.\BuildRelease.ps1 -Msix -CertificateThumbprint $thumbprint -Publisher $subject
Get-AuthenticodeSignature .\dist\JarvisIsland.msix
```

Only after verifying a valid trusted signature, use `Add-AppxPackage -Path .\dist\JarvisIsland.msix` and launch the packaged app from Start. Close the other instance first. This separate full-trust desktop package declares globalMediaControl and userNotificationListener. Open Notifications and request access from the UI. Windows may deny access. Do not disable signature checks or change trust policy. Validate identity, consent, revocation and uninstall in an isolated Windows profile before release. EXE installation does not register MSIX.

References: [Microsoft notification listener](https://learn.microsoft.com/en-us/windows/apps/develop/notifications/app-notifications/notification-listener), [uap3 capability schema](https://learn.microsoft.com/en-us/uwp/schemas/appxpackage/uapmanifestschema/element-uap3-capability-manual), [WASAPI loopback](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording).

## Distribution

The workflow builds on Windows, checks version tags against VERSION and stages a review artifact. It has read-only repository permission. No automatic push or publication. For a stable release, complete the test matrix, review the exact tree, verify the installer hash, obtain owner confirmation, then tag the tested commit and attach the matching installer, checksum and release notes.
