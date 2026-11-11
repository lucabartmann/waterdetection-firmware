# ADR 0004: Repository language and toolchain

Status: accepted

- All repository content (code, comments, docs, commit messages) is English.
- Build system: PlatformIO Core (installed via Homebrew), two environments:
  `atom` (hardware) and `native` (host unit tests with Unity).
- Strict warnings (`-Wall -Wextra -Werror`) apply to our sources only, via `build_src_flags`,
  because vendor framework C code does not build warning-free with C++-only flags.
