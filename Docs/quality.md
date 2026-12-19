# Development checks

Use `.\arc.cmd` on Windows or `./arc` on other supported shells.

| Command | Coverage |
| --- | --- |
| format | Pinned clang-format 20.1.8 for C/C++ |
| check | Whitespace, script syntax, formatting, strict compilation, domain tests and clang-tidy on domain tests where available |
| test | Standalone backend and capture state tests |
| build | CMake, Qt desktop, domain tests, support plane filter, Qt GUI and integration tests |
| run | Build, test and launch the desktop or execute a CLI trial |

The Windows checker provisions a local LLVM MinGW toolchain. The desktop uses the MinGW toolchain matching Qt. macOS and Linux checks expect Bash, curl, unzip and clang++ or a compatible CXX. The Linux CI job additionally runs ShellCheck, mandatory clang-tidy and AddressSanitizer plus UndefinedBehaviorSanitizer on the standalone tests. Windows CI builds and exercises Qt offscreen.

GUI tests use temporary datasets. The suite focuses and starts by clicking the actual QML controls, stops early, checks reopened JPEGs, imports a corrupt image alongside valid images, tests replay fidelity, verifies cancellation and checks PLY loading and truncation. CTest fails on QML binding loops and common runtime errors. Sample screenshots are saved in the build directory.

## Optional local data test

Set `ARC_REVIEW_SESSION` to an absolute path of a single existing scan session with a reconstruction before running `build`. The optional test opens that session and saves photos, points and available surface screenshots to the build directory. Only set `ARC_TEST_ISOLATE=1` to also request a new object extraction from a dense cloud. This writes a new object directory. Leave both variables unset during ordinary builds.

No hardware, cloud account, GPU or real photographs are required for the default tests.
