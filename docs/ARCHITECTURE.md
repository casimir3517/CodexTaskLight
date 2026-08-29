# Architecture

## Components

Codex Task Light is a single native Win32 process with four main responsibilities:

1. **Session watcher** — watches `%USERPROFILE%\.codex\sessions` with
   `ReadDirectoryChangesW` and reads newly appended JSONL records.
2. **State controller** — maps lifecycle events to a configurable set of task slots.
3. **Overlay renderer** — creates a layered, topmost light bar on selected monitors.
4. **Settings and tray UI** — manages configuration, preview, direct manipulation,
   acknowledgements, and process lifetime.

## Event flow

```text
Codex session JSONL
        |
        v
Directory watcher -> minimal parser -> fixed SignalPacket
                                      |
                                      v
                               task-slot state
                                  /       \
                                 v         v
                         overlay renderer  tray tooltip/menu
```

Codex Hooks can send the same fixed-format packet through a local named pipe when the
session watcher is unavailable. The session log remains authoritative for start and
completion events when both channels are active.

## Slot allocation

- The configured slot count is clamped to 1–12.
- A session keeps its existing slot while that slot remains available.
- Empty slots are used first.
- Acknowledged idle slots are reused before completed slots.
- Completed slots can be reused after their configured dim delay.
- Running slots are never evicted automatically.

## Rendering

Overlay and settings surfaces use double-buffered GDI painting. Animated overlays
invalidate without background erasure, preventing full-window flashes and reducing
visible compositor transitions.

## Trust boundaries

### Session files

Session JSONL is treated as untrusted input. Parsing is bounded by file-size, line
prefix, packet-size, and string-length limits. Only lifecycle metadata and a short
conversation prefix are retained.

### Named pipe

The Windows named pipe:

- rejects remote clients;
- uses a fixed packet version and fixed packet size;
- validates state and source enum ranges; and
- carries data only, never commands.

### Settings

The INI file is normalized on load. Numeric values and enums are clamped to supported
ranges before use.

## Network behavior

The application contains no network client. Build and publishing scripts may access
developer tooling, but the shipped executable does not make network requests.
