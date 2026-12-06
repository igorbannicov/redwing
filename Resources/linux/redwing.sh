#!/bin/sh
# Redwing looks for its models and libraries beside the executable, so start the real one, not a link to it.
app="$(dirname "$(readlink -f "$0")")/../lib/redwing/Redwing"

# On PipeWire the JACK driver needs PipeWire's own libjack (package pipewire-jack): pw-jack puts it first.
# A running JACK server keeps its own library.
if command -v pw-jack >/dev/null && ! pgrep -x 'jackd|jackdbus' >/dev/null; then
    export PIPEWIRE_LATENCY="${PIPEWIRE_LATENCY:-256/48000}"   # JACK's buffer; PipeWire's default is four times larger
    exec pw-jack "$app" "$@"
fi
exec "$app" "$@"
