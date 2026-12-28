# Build, formatting and license headers

[All guidelines](../index.md)

## CMake

- Keep test sources and test build files gitignored; do not add them to the repository. If verification requires temporary test targets, options, or subdirectories in tracked `CMakeLists.txt` files, remove that integration after testing and re-run CMake before finishing.
- After adding or removing any `.h`, `.hpp`, `.c`, or `.cpp` file, re-run CMake to update the build system before finishing.
- Several targets collect files at configure time. Run `cmake -S . -B _build` from the repository root to refresh the file lists. See the [build instructions](../../../README.md#building--minimum-requirements) for prerequisites and build commands.

## Formatting

- Do not run formatting manually after modifying `.h`, `.hpp`, `.c`, or `.cpp` files. Formatting is handled by the repository pre-commit hook for staged C/C++ files.

## License Headers

- Every new source file must start with the full project license header from [the license template](../../../gpl3.sln.licenseheader). This applies to both `.hpp` and `.cpp` files; do not use a shortened one-line header.
- When editing existing `.hpp` or `.cpp` files, preserve the full existing license header exactly unless the user explicitly asks to update it.
