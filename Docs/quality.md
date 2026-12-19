# Development checks

Run `./arc check` from a clone or `.\arc.cmd check` on Windows. Use `format` to rewrite C/C++ sources and `test` to run the selection tests alone. The first check downloads a verified formatter. Windows x64 uses Git Bash and downloads a local LLVM MinGW toolchain for these tests. On macOS and Linux the scripts currently expect clang++, Bash, curl and unzip. Use CXX to override the compiler with a compatible driver.

Checks cover whitespace, Bash syntax, clang-format, strict compiler warnings and the backend selection test. clang-tidy runs when available and is required in the Linux sanitizer job. CI also runs ShellCheck, AddressSanitizer and UndefinedBehaviorSanitizer on Linux.

The tests inject fake processors. No GPU drivers, reconstruction engines or Qt application are included yet. Extend the test runner with CMake/CTest as the application grows.
