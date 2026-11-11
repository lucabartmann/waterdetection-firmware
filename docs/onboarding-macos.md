# macOS onboarding

Reproduces the setup used for this project (Apple Silicon, macOS).

## 1. Check what is already installed
```sh
for c in brew python3 pio git gh clang-format clang-tidy; do printf "%s: " $c; command -v $c || echo missing; done
xcode-select -p
```
Needed: Homebrew, Xcode Command Line Tools (provides the host compiler for native tests),
Python 3, git, PlatformIO Core, LLVM (clang-format / clang-tidy).

## 2. Install what is missing
```sh
brew install platformio     # PlatformIO Core; bundles its own Python
brew install llvm           # clang-format, clang-tidy (binaries in /opt/homebrew/opt/llvm/bin)
```
Why the Homebrew bottle instead of `pip install platformio`: very new system Pythons
often lack compatible wheels for PlatformIO's dependencies.

## 3. First build
```sh
pio run -e atom             # downloads ESP32 toolchain + Arduino framework on first run
pio test -e native          # host unit tests
```

## 4. Serial port
Connect the ATOM Lite and run `ls /dev/cu.*`. A port such as `/dev/cu.usbserial-*` or
`/dev/cu.wchusbserial*` should appear (CH9102F or CP2104 depending on board revision).
Only if nothing appears, install the matching vendor driver (CH34x / Silicon Labs CP210x).

## 5. CLion (2026.1)

What was checked on PlatformIO Core 6.2.0, and what was not:

- `pio project init --ide clion` runs and prints "Updating metadata for the clion IDE", but it
  **does not generate a `CMakeLists.txt`** in this version (checked: none appears). Older
  PlatformIO versions did, and then needed regenerating after every `platformio.ini` change.
  Re-run the command after changing `platformio.ini` anyway; it is cheap.
- For code completion and clang-tidy, CLion needs a compilation database:
  ```sh
  pio run -e atom -t compiledb     # writes ./compile_commands.json (gitignored)
  ```
  Regenerate it when `platformio.ini` or the library set changes. `-e native` writes to the same
  file, so the last environment you ran wins.
- **Not verified** (needs the CLion UI, which was not driven here): the exact menu path to point
  CLion at `compile_commands.json`, and enabling its formatter/linter integration. Expected setup:
  1. Install the PlatformIO plugin, open the project folder.
  2. Settings, Editor, Code Style, C/C++: enable *ClangFormat* so `.clang-format` is used.
  3. Settings, Editor, Inspections, C/C++, General, Clang-Tidy: use `.clang-tidy` config files.
  4. If CLion reports unresolved includes, load `compile_commands.json` as the project's
     compilation database (File, Open, choose that file, "Open as Project").
  If a step differs in your version, the `.clang-format` / `.clang-tidy` files in the repo root are
  what matters; CI enforces them regardless of the IDE.

## 6. Building the installer page locally (optional)
`scripts/build-site.sh <version>` assembles the browser-installer site into `site/`. It needs
`node`/`npm` (`brew install node`), a built `atom-release` environment and the esptool that
PlatformIO downloaded. Serve it with `python3 -m http.server --directory site 8000` and open
`http://localhost:8000` in Chrome or Edge.

## 7. Linters match CI
CI installs `clang-format==22.1.8` and `clang-tidy==22.1.8` from PyPI, which are the versions
Homebrew's `llvm` provides at the time of writing. If formatting differs between your Mac and CI,
compare `clang-format --version` first.
