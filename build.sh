#!/usr/bin/env bash
# Build and package the WS43B firmware. Only an explicit flash command writes a board.
set -euo pipefail
cd "$(dirname "$0")"

device=()
if [[ $# == 2 && $1 == flash ]]; then
    port=$(readlink -f -- "$2") || exit 1
    if [[ ! -c $port || ! $port =~ ^/dev/tty(ACM|USB)[0-9]+$ ]]; then
        echo "Expected a connected USB serial port, got $2" >&2
        exit 1
    fi
    device=(--device "$port" --group-add "$(stat -c %g "$port")" --env "ESPPORT=$port")
elif [[ $# != 0 ]]; then
    echo "Usage: $0 [flash /dev/ttyACM0]" >&2
    exit 2
fi

docker run --rm --user "$(id -u):$(id -g)" \
    "${device[@]}" --env HOME=/tmp --env IDF_PRESET=WS43B \
    --volume "$PWD:/project" --workdir /project/source \
    espressif/idf:v6.1 bash -ec '
        git config --global --add safe.directory "$IDF_PATH/components/openthread/openthread"
        idf.py build
        (cd /project && python release.py)
        if [[ -n ${ESPPORT:-} ]]; then
            idf.py -p "$ESPPORT" flash
        fi
    '
