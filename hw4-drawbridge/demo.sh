#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
ip=127.0.0.1
port=${PORT:-41441}
trap 'for job in $(jobs -pr); do kill "$job" 2>/dev/null || true; done' EXIT
./build/server "$ip" "$port" --max-served 12 --shift-end 40 "$@" > build/server.log &
server=$!
sleep .1
kill -0 "$server"
./build/observer "$ip" "$port" &
observer=$!
sleep .1
./build/transport "$ip" "$port" car 2 .1 41 > build/car.log &
./build/transport "$ip" "$port" up .5 .2 42 > build/up.log &
./build/transport "$ip" "$port" down .5 .2 43 > build/down.log &
wait "$server"
wait "$observer"
wait
