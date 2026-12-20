#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build=${BUILD:-build}
port=${PORT:-41441}
ip=127.0.0.1
dir="$build/logs"
mkdir -p "$dir"
trap 'for job in $(jobs -pr); do kill "$job" 2>/dev/null || true; done' EXIT

launch() {
    local log=$1 app=$2
    shift 2
    if [[ $app == server ]]; then set -- --verbose 1 "$@"; fi
    "$build/$app" "$ip" "$port" "$@" > "$dir/$log" &
    pid=$!
}
until_seen() {
    for ((i=0;i<250;i++)); do
        if grep -q "$2" "$dir/$1"; then return; fi
        sleep .02
    done
    cat "$dir/$1"
    exit 1
}
fast=(--close-time .04 --open-time .04 --raise-time .12 --lower-time .04
      --ship-time .05 --car-time .25 --ship-wait .1 --group-size 2)

launch mixed server "${fast[@]}" --max-served 7 --shift-end 8
server=$pid
until_seen mixed ROAD_OPEN
launch first observer
first=$pid
launch second observer
second=$pid
until_seen first STATE
until_seen second STATE
launch cars transport car 10 0 42
cars=$pid
until_seen mixed CAR_ENTER
launch up transport up 8 1 43
up=$pid
launch down transport down 6 0 44
down=$pid
until_seen mixed RAISING
kill -TERM "$first"
wait "$first"
until_seen mixed 'OFFLINE observer'
launch third observer
third=$pid
wait "$server" "$second" "$up" "$down" "$third" "$cars"
for log in second up down third cars; do grep -q 'STOP max-served' "$dir/$log"; done
grep -q 'OFFLINE observer' "$dir/second"
grep -q 'SHIP_EXIT' "$dir/third"
grep -q 'TOTAL served=7 ' "$dir/mixed"
grep -q 'STATE' "$dir/third"
grep -q 'SHIP_ENTER' "$dir/second"
grep -q 'LOCKED' "$dir/mixed"
awk '
/ROAD_OPEN/ {state=1}
/ROAD_STOP/ {if(state!=1) exit 1; state=2}
/CLEARING/ {if(state!=2) exit 1; state=3}
/RAISING/ {if(car || state!=3) exit 1; state=4}
/SHIPS_PASSING/ {if(state!=4) exit 1; state=5}
/LOWERING/ {if(ship || state!=5) exit 1; state=6}
/LOCKED/ {if(state!=6) exit 1; state=7}
/OPENING/ {if(state!=7) exit 1; state=8}
/CAR_ENTER/ {if(state!=1 || car || ship) exit 1; car=1}
/CAR_EXIT/ {if(!car) exit 1; car=0}
/SHIP_ENTER/ {if(state!=5 || car || ship) exit 1; ship=1}
/SHIP_EXIT/ {if(!ship) exit 1; ship=0}
' <(grep '^\[' "$dir/mixed" | grep -v 'LEFT ')
echo 'OK: mixed, observer reconnect, observers, max-served'

launch shift server --shift-end .6 --car-cap 1 --car-time 2
server=$pid
until_seen shift ROAD_OPEN
launch queue transport car 100 0 1
cars=$pid
wait "$server" "$cars"
grep -q 'LEFT car=1' "$dir/shift"
grep -q REJECT "$dir/shift"
grep -q 'STOP shift-end' "$dir/queue"
echo 'OK: shift-end, overflow'

for strategy in fifo priority; do
    launch "$strategy" server "${fast[@]}" --strategy "$strategy" --ship-wait 10 --shift-end 5
    server=$pid
    until_seen "$strategy" ROAD_OPEN
    launch normal transport up .001 0 1
    up=$pid
    until_seen "$strategy" 'QUEUE up'
    launch prio transport down .001 1 2
    down=$pid
    until_seen "$strategy" 'QUEUE down'
    until_seen "$strategy" SHIP_EXIT
    kill -INT "$server"
    wait "$server" "$up" "$down"
    grep -q 'STOP signal' "$dir/normal"
done
grep -q 'GROUP up #1 .*1$' "$dir/fifo"
grep -q 'GROUP down #2 .*1$' "$dir/priority"
echo 'OK: fifo, priority, signal'

# Регистрация и три заявки одной записью. После отключения заявки сохраняются.
launch stream server --max-served 4 --car-time .08 --shift-end 5
server=$pid
until_seen stream ROAD_OPEN
launch monitor observer
monitor=$pid
until_seen monitor STATE
exec 3<>/dev/tcp/127.0.0.1/"$port"
printf 'C010' >&3
until_seen stream 'QUEUE car #3'
exec 3>&-
until_seen stream 'OFFLINE car'
launch newcar transport car .001 0 42
newcar=$pid
wait "$server" "$monitor" "$newcar"
grep -q 'TOTAL served=4 car=4' "$dir/monitor"
grep -q 'STOP max-served' "$dir/newcar"
echo 'OK: TCP stream, generator reconnect'

launch base server --max-served 1 --shift-end 3 --car-time .05 --verbose 0
server=$pid
until_seen base ROAD_OPEN
launch solo transport car 1 0 5
solo=$pid
wait "$server" "$solo"
grep -q 'CAR_EXIT' "$dir/solo"
if grep -q 'CAR_ENTER' "$dir/base"; then exit 1; fi
echo 'OK: no observer'
