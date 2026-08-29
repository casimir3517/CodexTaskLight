# Changelog

All notable changes to Codex Task Light are documented in this file.

The project follows [Semantic Versioning](https://semver.org/).

## [Unreleased]

No unreleased changes yet.

## [1.4.0] - 2026-08-30

Initial public open-source release.

### Added

- Configurable task-slot count from 1 to 12.
- In-memory conversation previews appended to project labels.
- Visual thumbnails for rectangle, rounded, and capsule shape choices.
- Visible application version in the settings window and executable metadata.
- English-first open-source documentation and contribution guidelines.

### Changed

- Task labels now use the `project name - conversation preview` format.
- Release packaging now includes English and Simplified Chinese documentation.
- Generated binaries and archives are published as release assets instead of being
  committed to source control.

### Fixed

- Eliminated full-window flashing caused by erased whole-page redraws.
- Added double-buffered painting for the settings surface and animated overlays.
- Removed redundant layered-window and duplicate repaint operations.

### Security and privacy

- Conversation previews are limited to 14 Unicode characters and remain in memory.
- The application continues to reject remote named-pipe clients and performs no
  network requests.
