#!/bin/bash
# The eight suites of faustcheck on the programs of faustcheck.json, some at a time: `scripts/check.sh [JOBS]`.
cd "$(dirname "$0")/.." && mkdir -p build
suite() {
  local cases
  case $1 in
    pitch|clicks) cases="note";;
    long|sr|precision) cases="line|voice";;
    *) cases="acid|voice|line";;
  esac
  python3 -m faustcheck "$1" faustcheck.json -k "$cases" > "build/check-$1.txt" 2>&1
  local code=$?
  grep -E "^\[(fail|$1)|not judged|failed|Error" "build/check-$1.txt" | cut -c1-250
  return $code
}
export -f suite
echo extremes jumps reinit sr precision pitch clicks long | tr ' ' '\n' | xargs -P "${1:-3}" -n 1 bash -c 'suite "$0"'
