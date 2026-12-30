#!/usr/bin/env bash
# Configures, builds and tests on Linux, inside the flake's dev shell when nix is available.
set -euo pipefail

usage() {
    echo "usage: tools/build.sh [--config Release|Debug] [--no-tests] [--build-dir DIR]"
    echo "DIR is relative to the repository root (default: build)."
}

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
config=Release
tests=1
build_dir=build
args=("$@")

while [ $# -gt 0 ]; do
    case "$1" in
        --config)    config="${2:?--config needs a value}"; shift 2 ;;
        --build-dir) build_dir="${2:?--build-dir needs a value}"; shift 2 ;;
        --no-tests)  tests=0; shift ;;
        -h|--help)   usage; exit 0 ;;
        *)           echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

if [ -z "${IN_NIX_SHELL:-}" ] && command -v nix >/dev/null; then
    exec nix develop "$root" --command bash "$root/tools/build.sh" "${args[@]}"
fi

case "$build_dir" in
    /*) build="$build_dir" ;;
    *)  build="$root/$build_dir" ;;
esac

cmake -S "$root" -B "$build" -G Ninja "-DCMAKE_BUILD_TYPE=$config"
cmake --build "$build"
if [ "$tests" -eq 1 ]; then
    ctest --test-dir "$build" --output-on-failure -j 8
fi
