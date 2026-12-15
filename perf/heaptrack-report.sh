#!/usr/bin/env bash

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
PROFILE_DIR="$SCRIPT_DIR/../../afterworld/build"
heaptrack_file="$1"

if [[ -z "$heaptrack_file" ]]; then
  heaptrack_file=$(find "$PROFILE_DIR" -maxdepth 1 -type f \
    \( -name 'heaptrack.*.gz' -o -name 'heaptrack.*.zst' \) \
    -printf '%T@ %p\n' | sort -nr | head -n1 | cut -d' ' -f2-)
fi

if [[ -z "$heaptrack_file" ]]; then
  echo "no heaptrack profile found in $PROFILE_DIR"
  echo "run ./run.sh heaptrack first"
  exit 1
fi

heaptrack_print "$heaptrack_file"
