# Changelog

All notable changes to Slate are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

### Changed

### Fixed

## [0.3.0] - 2026-11-30

### Added
- `slate_ref` / `slate_ref_bytes` / `slate_ref_i64` / `slate_ref_u64`: find or insert a key and get
  a pointer to its stored value, plus the `SLATE_INSERTED` result code and the `SLATE_REF` macro.
- `SLATE_FROM_INT` / `SLATE_FROM_UINT` / `SLATE_TO_INT` / `SLATE_TO_UINT` to store integers in
  values.

### Changed
- **Breaking:** the `slate_set*` functions and `SLATE_SET` take a `void** previous` that receives
  the replaced value.
- **Breaking:** the `slate_delete*` functions and `SLATE_DELETE` take a `void** value` that
  receives the removed value.
- **Breaking:** `slate_each_fn` and `slate_delete_if_fn` receive `void** value`, so callbacks can
  rewrite values in place.

### Fixed
- Wrong CHANGELOG links

## [0.2.0] - 2026-11-30

### Added
- New tests

### Changed
- Keys up to 11 bytes are stored in the slot and incur no allocation cost.

### Fixed
- MSVC C4701 warning in the probe test

## [0.1.0] - 2026-10-24

### Added
- Initial release

[Unreleased]: https://github.com/zaerl/slate/compare/v0.3.0...HEAD
[0.3.0]: https://github.com/zaerl/slate/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/zaerl/slate/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/zaerl/mojibake/releases/tag/v0.1.0
