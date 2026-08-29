# Codex Task Light

<p align="center">
  <img src="CodexTaskLight/assets/CodexTaskLight-icon-master.png" width="128" height="128" alt="Codex Task Light icon">
</p>

<p align="center">
  <img alt="Version 1.4.0" src="https://img.shields.io/badge/version-v1.4.0-1677ff">
  <img alt="Windows 11 x64" src="https://img.shields.io/badge/platform-Windows%2011%20x64-0078d4">
  <img alt="C++20" src="https://img.shields.io/badge/language-C%2B%2B20-00599c">
  <img alt="MIT License" src="https://img.shields.io/badge/license-MIT-2ea44f">
</p>

<p align="center">
  A lightweight, native Windows task-status light for Codex.
</p>

<p align="center">
  English | <a href="README.zh-CN.md">简体中文</a>
</p>

> [!IMPORTANT]
> Codex Task Light is an independent community project. It is not affiliated with,
> endorsed by, or sponsored by OpenAI. “Codex” is used only to describe product
> compatibility.

## Overview

Codex Task Light monitors local Codex session lifecycle records and displays task
state as a slim, always-on-top light bar. It helps you notice when a long-running
task completes, fails, or needs input without repeatedly checking the Codex window.

The application is written in native Win32 C++20 and statically links the Visual C++
runtime. It does not require Python, .NET, Node.js, or a separate installer.

## Highlights

- Tracks running, waiting-for-input, completed, and failed task states.
- Supports 1–12 simultaneous task slots, configurable from the GUI.
- Labels each slot as `project name - conversation preview`.
- Offers rectangle, rounded, and capsule bar shapes with visual thumbnails.
- Supports steady, breathing, and blinking effects with independent colors and timing.
- Can appear on the top, bottom, left, or right edge of one or all monitors.
- Includes direct on-screen dragging and resizing.
- Runs from a single portable executable and can start automatically with Windows.
- Performs no network requests and does not read files from your projects.

## Download and quick start

1. Open the repository's [**Releases** page](https://github.com/casimir3517/CodexTaskLight/releases).
2. Download one of these assets:
   - `CodexTaskLight.exe` — the standalone executable without an archive.
   - `CodexTaskLight-win11-x64-single-file.zip` — one executable.
   - `CodexTaskLight-win-x64-portable.zip` — executable plus documentation.
3. If you downloaded a ZIP archive, extract it to a writable folder.
4. Run `CodexTaskLight.exe` from a writable folder.
5. Wait until the header says that Codex session monitoring is ready.
6. Start or continue a Codex task, then choose **Save and apply** in the settings window.

The first normal launch registers the app for the current user's Windows startup.
No administrator privileges are required. You can disable it later from
**Windows Settings → Apps → Startup**.

## Status colors

| State | Default appearance | Meaning |
| --- | --- | --- |
| Running | Blue, slow breathing | Codex is working |
| Needs input | Orange, breathing | Approval, an answer, or more information is required |
| Completed | Green, steady | The task completed successfully |
| Failed | Red, blinking | The task failed, was aborted, or reported a blocker |
| Idle | Hidden | No active notification |

Completed tasks dim after 30 seconds by default while retaining their slot. Set the
delay to `0` to keep the original brightness.

## Configuration

The settings window supports:

- 1–12 task slots.
- Primary monitor only or all monitors.
- Top, bottom, left, or right placement.
- Bar thickness, length, edge distance, and along-edge offset.
- Rectangle, rounded, or capsule shape.
- Corner radius, maximum brightness, and soft gradient rendering.
- Per-state color, effect, and animation period.
- Live preview and direct drag/resize mode.

Settings are stored in `CodexTaskLight.ini` next to the executable when that folder
is writable. Otherwise, the app uses
`%LOCALAPPDATA%\CodexTaskLight\CodexTaskLight.ini`.

## Task labels and privacy

The primary integration watches changes under `%USERPROFILE%\.codex\sessions`.
From newly appended records, it extracts only:

- task lifecycle events;
- session and turn identifiers;
- the final directory name of the workspace path; and
- up to the first 14 Unicode characters of the latest user message for the label.

The short conversation preview exists only in process memory. It is not written to
the configuration file or runtime status file. Codex Task Light does not inspect
project files, transmit telemetry, or make network requests.

The application also supports Codex Hooks and a local Windows named pipe as a
fallback. The pipe rejects remote clients, accepts only fixed-format status packets,
and does not expose a command interface.

See [Security and privacy](SECURITY.md) and
[Architecture](docs/ARCHITECTURE.md) for more detail.

## Build from source

### Requirements

- Windows 11 x64
- Visual Studio 2022 Build Tools or Visual Studio 2022
- Desktop development with C++ workload
- A Windows 10/11 SDK
- PowerShell 7 or Windows PowerShell 5.1

### Build

```powershell
.\scripts\build.ps1 -Configuration Release
```

The script:

1. builds the native x64 executable;
2. rejects unexpected runtime dependencies;
3. runs the built-in self-test;
4. performs a portable end-to-end verification in a Unicode path;
5. creates release archives and SHA-256 checksums.

Generated artifacts are written to `release\`.

For a local debug build without publishing artifacts:

```powershell
.\scripts\build.ps1 -Configuration Debug -SkipPublish
```

## Command-line diagnostics

```powershell
.\CodexTaskLight.exe --self-test
.\CodexTaskLight.exe --runtime-status
.\CodexTaskLight.exe --signal running
.\CodexTaskLight.exe --signal needs-input
.\CodexTaskLight.exe --signal completed
.\CodexTaskLight.exe --signal failed
.\CodexTaskLight.exe --signal idle
```

`--signal` is intended for preview and development testing. A real connection is
confirmed only when the GUI reports a successful Codex connection and
`--runtime-status` reports `codex-session-log` as its source.

## Project layout

```text
CodexTaskLight/
  assets/                 Application icon sources
  src/main.cpp            Win32 UI, overlays, watcher, tray, and IPC
  src/settings.cpp        Portable INI settings
scripts/
  build.ps1               Build, verification, and packaging
  verify-portable.ps1     End-to-end portable test
docs/
  ARCHITECTURE.md         Design and trust boundaries
```

## Known limitations

- Version 1.4.0 supports Windows 11 x64 only.
- The v1.4.0 application UI is Simplified Chinese; project documentation and
  contribution workflows are English-first.
- Codex session record formats may change in future Codex versions.
- The public build is unsigned and may show an “Unknown publisher” warning.

## Contributing

Contributions are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a
pull request. For support and feature discussions, see [SUPPORT.md](SUPPORT.md).

## Version history

See [CHANGELOG.md](CHANGELOG.md). Release-specific notes for v1.4.0 are available in
[docs/releases/v1.4.0.md](docs/releases/v1.4.0.md).

## License

Codex Task Light is released under the [MIT License](LICENSE).
