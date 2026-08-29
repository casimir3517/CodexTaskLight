# Contributing to Codex Task Light

Thank you for considering a contribution.

## Before you start

- Search existing issues before opening a new one.
- Keep pull requests focused on one problem or feature.
- Do not include credentials, private Codex logs, user prompts, or personal paths in
  issues, tests, screenshots, or commits.
- For vulnerabilities, follow [SECURITY.md](SECURITY.md) instead of opening a public
  issue.

## Development setup

You need Windows 11 x64, Visual Studio 2022 C++ Build Tools, a Windows SDK, and
PowerShell.

```powershell
git clone <repository-url>
cd CodexTaskLight
.\scripts\build.ps1 -Configuration Debug -SkipPublish
.\build\Debug\CodexTaskLight.exe --self-test
```

## Code guidelines

- Use C++20 and the existing native Win32 architecture.
- Preserve the no-runtime-dependency and no-network-request design.
- Keep all IPC local, fixed-format, and non-command-executing.
- Treat Codex session data as private and minimize all parsed content.
- Avoid adding background services or administrator requirements.
- Match the surrounding style and compile with warning level 4.

## Testing

Run a release build before submitting a pull request:

```powershell
.\scripts\build.ps1 -Configuration Release
```

This command performs unit-style self-tests, dependency validation, portable-path
testing, real-format session lifecycle simulation, and archive generation.

For UI changes, also verify:

- 100%, 125%, and 150% display scaling where possible;
- horizontal and vertical bar positions;
- one and multiple monitors;
- steady, breathing, and blinking effects; and
- task counts at both the minimum and maximum values.

## Pull requests

Include:

- a concise description of the problem and solution;
- relevant issue links;
- testing performed;
- screenshots for visible UI changes; and
- an entry under `Unreleased` in `CHANGELOG.md` for user-visible changes.

By contributing, you agree that your contribution is licensed under the MIT License.
