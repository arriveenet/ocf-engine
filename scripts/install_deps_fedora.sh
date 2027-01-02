#!/usr/bin/env bash
# Installs the packages needed to build OCF Engine on Fedora
set -euo pipefail

usage() {
    cat <<'USAGE'
Usage: scripts/install_deps_fedora.sh [options]

Installs only the packages that are missing, using sudo dnf.

Options:
  -n, --dry-run    List the missing packages without installing them
  -y, --yes        Do not ask for confirmation
  -h, --help       Show this help
USAGE
}

packages=(
    # Build tools
    gcc-c++
    cmake
    ninja-build
    pkgconf-pkg-config

    # Vulkan
    vulkan-headers
    vulkan-loader-devel
    vulkan-validation-layers    # Debug builds do not start without it
    glslc                       # Compiles engine/ocf/renderer/shaders during the build

    # GLFW (X11 and Wayland)
    mesa-libGL-devel
    libX11-devel
    libXcursor-devel
    libXext-devel
    libXi-devel
    libXinerama-devel
    libXrandr-devel
    libxkbcommon-devel
    wayland-devel
)

dry_run=false
dnf_args=()

while [[ $# -gt 0 ]]; do
    case "$1" in
        -n|--dry-run) dry_run=true ;;
        -y|--yes)     dnf_args+=(-y) ;;
        -h|--help)    usage; exit 0 ;;
        *)            echo "error: unknown argument: $1" >&2; usage >&2; exit 1 ;;
    esac
    shift
done

if ! command -v dnf >/dev/null || ! command -v rpm >/dev/null; then
    echo "error: this script is for Fedora (dnf and rpm were not found)" >&2
    exit 1
fi

missing=()
for package in "${packages[@]}"; do
    rpm -q --whatprovides "$package" >/dev/null 2>&1 || missing+=("$package")
done

if [[ ${#missing[@]} -eq 0 ]]; then
    echo "All ${#packages[@]} packages are already installed"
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
"${sudo[@]}" dnf install "${dnf_args[@]}" "${missing[@]}"
