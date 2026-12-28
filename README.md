# OCF Engine
OCF Engine is a cross-platform game engine that supports 2D and 3D games.

## Build
Requirements:
- CMake 3.20 or later
- A C++20 compiler with `std::format` (GCC 13 or later)
- Vulkan SDK (or the Vulkan development packages of your Linux distribution)

On Linux, these scripts install everything that is missing (add `--dry-run` to only list it):
```
scripts/install_deps_fedora.sh    # Fedora
scripts/install_deps_debian.sh    # Debian 13, Ubuntu 24.04 or later
```

Linux:
```
scripts/build.sh
```

Windows:
```
scripts\build.bat
```

Both scripts take the same arguments:

| Argument | Description |
| --- | --- |
| `debug` / `release` | Build type (default: `debug`). Built in `build_debug` or `build_release` |
| `-o DIR`, `--output DIR` | Build in `DIR` instead, relative to the current directory. Use a different one for each build type |
| `-c`, `--clean` | Delete the build directory first |
| `-t`, `--test` | Run the unit tests after building |
| `-- <args>` | Pass the remaining arguments to the CMake configure step |

For example, `scripts/build.sh release --clean --test` makes a clean release build and runs the tests.
