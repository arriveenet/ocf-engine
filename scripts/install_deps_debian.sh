#!/usr/bin/env bash
# Installs the packages needed to build OCF Engine on Debian, Ubuntu and their derivatives
set -euo pipefail

usage() {
    cat <<'USAGE'
Usage: scripts/install_deps_debian.sh [options]

Installs only the packages that are missing, using sudo apt-get.
Needs Debian 13, Ubuntu 24.04 or later for the default g++ to be new enough.

Options:
  -n, --dry-run    List the missing packages without installing them
  -y, --yes        Do not ask for confirmation
  -h, --help       Show this help
USAGE
}

packages=(
    # Build tools
    g++
    cmake
    ninja-build
    pkg-config

    # Vulkan
    libvulkan-dev
    vulkan-validationlayers     # Debug builds do not start without it
    glslc                       # Compiles engine/ocf/renderer/shaders during the build

    # GLFW (X11 and Wayland)
    libgl-dev
    libx11-dev
    libxcursor-dev
    libxext-dev
    libxi-dev
    libxinerama-dev
    libxrandr-dev
    libxkbcommon-dev
    libwayland-dev
)

# The engine uses std::format, which libstdc++ has since GCC 13
check_compiler() {
    local version
    version="$(g++ -dumpversion 2>/dev/null | cut -d. -f1)" || return 0
    if [[ "$version" =~ ^[0-9]+$ ]] && (( version < 13 )); then
        echo "warning: g++ $version is too old, OCF Engine needs GCC 13 or later" >&2
    fi
}

dry_run=false
apt_args=()

while [[ $# -gt 0 ]]; do
    case "$1" in
        -n|--dry-run) dry_run=true ;;
        -y|--yes)     apt_args+=(-y) ;;
        -h|--help)    usage; exit 0 ;;
        *)            echo "error: unknown argument: $1" >&2; usage >&2; exit 1 ;;
    esac
    shift
done

if ! command -v apt-get >/dev/null || ! command -v dpkg-query >/dev/null; then
    echo "error: this script is for Debian and Ubuntu (apt-get and dpkg-query were not found)" >&2
    exit 1
fi

missing=()
for package in "${packages[@]}"; do
    # A removed package can still be known to dpkg, so check the status itself
    status="$(dpkg-query -W -f='${db:Status-Status}\n' "$package" 2>/dev/null || true)"
    grep -qx installed <<<"$status" || missing+=("$package")
done

if [[ ${#missing[@]} -eq 0 ]]; then
    echo "All ${#packages[@]} packages are already installed"
    check_compiler
    exit 0
fi

echo "Missing packages:"
printf '  %s\n' "${missing[@]}"

if $dry_run; then
    exit 0
fi

sudo=()
if [[ $EUID -ne 0 ]]; then
    sudo=(sudo)
fi
"${sudo[@]}" apt-get update
"${sudo[@]}" apt-get install "${apt_args[@]}" "${missing[@]}"
check_compiler
