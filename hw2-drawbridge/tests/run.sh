#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build=${BUILD:-build}
mkdir -p "$build/logs"
cp tests/check.awk "$build/logs/"
cd "$build/logs"
for app in bridge bridge_cond; do
    exe="../$app"
    run_case() {
        local file="$app-$1.txt"
        shift
        timeout -k 1 8 "$exe" "$@" > "$file"
        cmp sim.log "$file"
        awk -f check.awk "$file"
    }

    run_case mixed --max-served=7 --car-lambda=15 --ship-lambda-up=8 \
        --ship-lambda-down=6 --car-cross=.25 --ship-pass=.03 --barrier-close=.02 \
        --barrier-open=.02 --raise=.03 --lower=.03 --max-ship-wait=0 --max-group=2
    awk -v mixed=1 -f check.awk "$app-mixed.txt"
    grep -q 'SERVED total=7 ' "$app-mixed.txt"
    grep -q 'LOCKED' "$app-mixed.txt"

    for strategy in fifo priority; do
        run_case "$strategy" --car-lambda=0 --ship-lambda-up=35 --ship-lambda-down=0 \
            --prio-prob-ship=.5 --barrier-close=.08 --raise=.12 --ship-pass=.01 \
            --max-served=2 --group-strategy="$strategy" --seed=1
    done
    grep -q 'GROUP up id=1 place=1' "$app-fifo.txt"
    awk '$3=="ARRIVE" {p[$5]=$6} $3=="GROUP" && $6=="place=1" && p[$5]=="priority=1" {found=1}
         END {exit !found}' "$app-priority.txt"

    run_case shift --car-lambda=100 --ship-lambda-up=0 --ship-lambda-down=0 \
        --car-cap=1 --car-cross=3 --shift-end=.25
    grep -q 'STOP shift-end' "$app-shift.txt"
    grep -q 'LEFT cars=1' "$app-shift.txt"
    grep -q 'REJECT car' "$app-shift.txt"

    "$exe" --max-served=0 --car-lambda=100 --car-cross=30 > "$app-signal.txt" &
    pid=$!
    for ((i=0;i<100;i++)); do
        if grep -q CAR_ENTER "$app-signal.txt"; then break; fi
        sleep .01
    done
    kill -INT "$pid"
    wait "$pid"
    grep -q 'STOP SIGINT' "$app-signal.txt"
    grep -q CAR_ENTER "$app-signal.txt"
    awk -f check.awk "$app-signal.txt"
    if "$exe" --car-cap=0 > /dev/null 2>&1; then exit 1; fi
    run_case stress --car-lambda=800 --ship-lambda-up=700 --ship-lambda-down=600 \
        --car-cross=0 --ship-pass=0 --barrier-close=0 --barrier-open=0 --raise=0 \
        --lower=0 --max-served=1000 --max-ship-wait=.01 --max-car-wait=.01 \
        --group-strategy=priority
    grep -q 'SERVED total=1000 ' "$app-stress.txt"
    echo "$app OK"
done
