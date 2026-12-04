#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: summarize-chain.sh <results directory>" >&2
  echo "for runs of --task linear: groups the runs by name without the seed" >&2
  exit 2
fi

awk -F'\t' '
  function value_of(name) {
    return (name in column) ? last[column[name]] : ""
  }
  function close_run() {
    if (group == "") {
      return
    }
    if (!(group in runs)) {
      order[++groups] = group
    }
    ++runs[group]
    for (k = 1; k <= name_count; ++k) {
      value = value_of(names[k])
      if (value != "") {
        sum[group, k] += value
        ++count[group, k]
        if (value >= 0.999) ++right[group, k]
      }
    }
  }
  BEGIN {
    name_count = split("answers,calc1,calc2,bits,inputs1,inputs2", names, ",")
  }
  FNR == 1 {
    close_run()
    group = FILENAME
    sub(/.*\//, "", group)
    sub(/\.tsv$/, "", group)
    sub(/-[0-9]+$/, "", group)
    split("", column)
    split("", last)
  }
  $1 == "header" { for (i = 2; i <= NF; ++i) column[$i] = i }
  $1 == "row" { for (i = 2; i <= NF; ++i) last[i] = $i }
  END {
    close_run()
    printf "%-38s %4s %9s %9s %9s", "runs named", "runs", "ans>=99.9",
      "c1>=99.9", "c2>=99.9"
    for (k = 1; k <= name_count; ++k) {
      printf " %8s", names[k]
    }
    printf "\n"
    for (g = 1; g <= groups; ++g) {
      group = order[g]
      printf "%-38s %4d", group, runs[group]
      for (k = 1; k <= 3; ++k) {
        if (count[group, k] > 0) {
          printf " %9d", right[group, k]
        } else {
          printf " %9s", "-"
        }
      }
      for (k = 1; k <= name_count; ++k) {
        if (count[group, k] > 0) {
          printf " %7.1f%%", 100 * sum[group, k] / count[group, k]
        } else {
          printf " %8s", "-"
        }
      }
      printf "\n"
    }
  }' "$1"/*.tsv
