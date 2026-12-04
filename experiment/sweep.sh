#!/bin/sh
set -eu

if [ "$#" -ne 3 ]; then
  echo "usage: sweep.sh <binary> <jobs file> <results directory>" >&2
  echo "each line of the jobs file: <name> <options of calculator-experiment>" >&2
  exit 2
fi

BINARY=$1
JOBS=$2
RESULTS=$3
export BINARY RESULTS

mkdir -p "$RESULTS"
xargs -P "$(nproc)" -L 1 \
  sh -c 'name=$0; "$BINARY" "$@" > "$RESULTS/$name.tsv"' < "$JOBS"
