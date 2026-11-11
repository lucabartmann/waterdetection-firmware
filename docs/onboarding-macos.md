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
1. Install the PlatformIO plugin, open the project folder.
2. Generate project files: `pio project init --ide clion`.
   **Re-run this after every change to `platformio.ini`**; `CMakeLists.txt` is generated from it
   and does not update itself.
3. clang-format: Settings → Editor → Code Style → enable ClangFormat, which picks up `.clang-format`.
4. clang-tidy: Settings → Editor → Inspections → C/C++ → General → Clang-Tidy, enable
   "Use .clang-tidy config files". CLion needs a compile database (generated via the
   CMake project), otherwise tidy has no include paths.
