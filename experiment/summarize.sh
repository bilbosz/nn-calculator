#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: summarize.sh <results directory>" >&2
  echo "groups the runs by name without the seed and prints one line each" >&2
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
    calculator = value_of("calculator")
    multiply = value_of("*answers")
    if (calculator != "" && calculator >= 0.999) ++calculator_right[group]
    if (multiply != "" && multiply >= 0.999) ++multiply_right[group]
    for (k = 1; k <= name_count; ++k) {
      value = value_of(names[k])
      if (value != "") {
        sum[group, k] += value
        ++count[group, k]
        if (k > 5) shown = name_count
      }
    }
  }
  BEGIN {
    name_count = split("+answers,*answers,^answers,=answers,calculator,+calc,^calc,=calc", names, ",")
    split("+,*,^,=,calc,+calc,^calc,=calc", titles, ",")
    shown = 5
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
    printf "%-34s %4s %10s %9s", "runs named", "runs", "calc>=99.9", "*>=99.9"
    for (k = 1; k <= shown; ++k) {
      printf " %7s", titles[k]
    }
    printf "\n"
    for (g = 1; g <= groups; ++g) {
      group = order[g]
      printf "%-34s %4d %10d %9d", group, runs[group],
        calculator_right[group], multiply_right[group]
      for (k = 1; k <= shown; ++k) {
        if (count[group, k] > 0) {
          printf " %6.1f%%", 100 * sum[group, k] / count[group, k]
        } else {
          printf " %7s", "-"
        }
      }
      printf "\n"
    }
  }' "$1"/*.tsv
