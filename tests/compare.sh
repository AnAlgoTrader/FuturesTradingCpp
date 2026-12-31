#!/usr/bin/env bash
# Compares C++ and C# output on many random tick streams. Needs the .NET 10 SDK
# and a build in ./build. Usage: tests/compare.sh <path to FootPrintTrader folder>
set -euo pipefail
cd "$(dirname "$0")/.."
export TZ=Europe/Madrid
work=$(mktemp -d)
dotnet build tests/reference -c Release -o "$work/ref" -p:Original="$(realpath "$1")" >/dev/null
for seed in $(seq 1 40); do
    python3 tests/generate_ticks.py "$seed" 260 13 >"$work/ticks"
    # window 0 turns the previous-quote rule off in practice; 1 hour keeps it always on
    for window in 0 3600000; do
        dotnet "$work/ref/Reference.dll" "$work/ticks" "$window" >"$work/expected"
        build/FootprintReplay "$work/ticks" "$window" "$work/expected" || { echo "seed $seed window $window"; exit 1; }
    done
    cat "$work/expected" >>"$work/all"
done
echo "All streams match. Snapshots containing each signal:"
for s in SAB BAB BXH SXH BRK BRD FBO FBD; do echo "  $s $(grep -c "$s" "$work/all" || true)"; done
for d in Bullish Bearish; do echo "  divergence $d $(grep -c "\"deltaDivergence\":\"$d\"" "$work/all" || true)"; done
