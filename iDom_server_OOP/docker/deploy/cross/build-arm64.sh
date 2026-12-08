#!/bin/sh
set -eu

project_root=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
build_dir="$project_root/docker/deploy/cross/build-arm64"
binary="$build_dir/iDom_server-CMAKE"
build_jobs=${BUILD_JOBS:-12}

case "$build_jobs" in
    ''|*[!0-9]*|0)
        echo "BUILD_JOBS must be a positive integer." >&2
        exit 2
        ;;
esac

cmake -S "$project_root" -B "$build_dir"
cmake --build "$build_dir" --parallel "$build_jobs"
file "$binary"
