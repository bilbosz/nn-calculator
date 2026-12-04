#!/bin/sh
set -eu

if [ "$#" -lt 1 ]; then
  echo "usage: show.sh <results directory> [columns] [history]" >&2
  echo "columns: names from the header row, separated by commas" >&2
  echo "history: any third argument prints every measurement, not the last" >&2
  exit 2
fi

RESULTS=$1
COLUMNS_WANTED=${2:-*answers,calculator,operands}
HISTORY=${3:-}

for file in "$RESULTS"/*.tsv; do
  awk -F'\t' -v name="$(basename "$file" .tsv)" \
    -v wanted_list="$COLUMNS_WANTED" -v history="$HISTORY" '
    BEGIN { wanted_count = split(wanted_list, wanted, ",") }
    $1 == "header" { for (i = 2; i <= NF; ++i) column[$i] = i }
    $1 == "row" {
      ++rows
      for (k = 1; k <= wanted_count; ++k) {
        value = (wanted[k] in column) ? $(column[wanted[k]]) : "-"
        last[k] = value
        all[k] = all[k] " " value
      }
    }
    END {
      printf "%-30s", name
      for (k = 1; k <= wanted_count; ++k) {
        printf "  %s:%s", wanted[k], history == "" ? " " last[k] : all[k]
      }
      printf "\n"
    }' "$file"
done
