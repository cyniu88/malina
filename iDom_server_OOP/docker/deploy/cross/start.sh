#!/bin/sh
set -eu

cross_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_root=$(CDPATH= cd -- "$cross_dir/../../../.." && pwd)
compose_file="$cross_dir/docker-compose.yml"
image_name=idom-arm64-builder:bookworm

cd "$repo_root"

if ! docker image inspect "$image_name" >/dev/null 2>&1; then
    docker compose -f "$compose_file" build arm64-builder
fi

LOCAL_UID="$(id -u)" LOCAL_GID="$(id -g)" \
    docker compose -f "$compose_file" run --rm arm64-builder
