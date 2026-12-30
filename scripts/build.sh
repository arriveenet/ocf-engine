#!/usr/bin/env bash
# Configures and builds OCF Engine on Linux (build.bat is the Windows version)
set -euo pipefail

usage() {
    cat <<'USAGE'
Usage: scripts/build.sh [debug|release] [options] [-- <cmake configure args>]

  debug, release   Build type (default: debug). Built in build_debug or build_release

Options:
  -o, --output DIR Build in DIR instead, relative to the current directory
  -c, --clean      Delete the build directory first
  -t, --test       Run the unit tests after building
  -h, --help       Show this help

Arguments after -- are passed to the CMake configure step, for example:
  scripts/build.sh release -- -DOCF_ENABLE_IMGUI=OFF
CMake remembers them in the build directory. To go back, use --clean or set the option again.
USAGE
}

build_type=Debug
build_dir=
clean=false
run_tests=false

while [[ $# -gt 0 ]]; do
    case "$1" in
        debug)      build_type=Debug ;;
        release)    build_type=Release ;;
        -o|--output)
            if [[ -z "${2:-}" || "$2" == -* ]]; then
                echo "error: $1 needs a directory" >&2
                exit 1
            fi
            build_dir="$2"
            [[ "$build_dir" == /* ]] || build_dir="$PWD/$build_dir"
            shift ;;
        -c|--clean) clean=true ;;
        -t|--test)  run_tests=true ;;
        -h|--help)  usage; exit 0 ;;
        --)         shift; break ;;
        *)          echo "error: unknown argument: $1" >&2; usage >&2; exit 1 ;;
    esac
    shift
done
# The remaining arguments ("$@") are for CMake

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
build_dir="${build_dir:-$PWD/build_${build_type,,}}"

if [[ -f "$build_dir/CMakeLists.txt" ]]; then
    echo "error: $build_dir is a source directory" >&2
    exit 1
fi

if $clean && [[ -e "$build_dir" ]]; then
    # --output can name any directory, so only delete what CMake made
    if [[ ! -f "$build_dir/CMakeCache.txt" ]]; then
        echo "error: not deleting $build_dir: it has no CMakeCache.txt" >&2
        exit 1
    fi
    echo "==> Deleting $build_dir"
    rm -rf -- "$build_dir"
fi

# The generator can only be chosen the first time, so an existing build directory keeps its own
generator=()
if [[ ! -f "$build_dir/CMakeCache.txt" && -z "${CMAKE_GENERATOR:-}" && " $* " != *" -G"* ]] \
        && command -v ninja >/dev/null; then
    generator=(-G Ninja)
fi

echo "==> Configuring $build_dir ($build_type)"
cmake -S . -B "$build_dir" "${generator[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON "$@"

echo "==> Building"
cmake --build "$build_dir" --parallel

if $run_tests; then
    echo "==> Testing"
    "$build_dir/engine/test/test_ocfengine"
    "$build_dir/tools/respack/test/test_respack"
fi
