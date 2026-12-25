#!/bin/sh
# private_api_test.sh <nm> <binary>
#
# Fails, naming them, while the binary uses symbols of Qt's private API. Run apart, so that nm
# failing fails the test, and only where nm shows which Qt version each symbol is from.
set -eu
symbols="$("$1" -D --undefined-only "$2")"
if ! printf '%s\n' "$symbols" | grep -q '@Qt_'; then
    echo "$1 shows no Qt symbol versions for $2, so it cannot tell private API from public" >&2
    exit 1
fi
used="$(printf '%s\n' "$symbols" | grep PRIVATE_API || true)"
if [ -n "$used" ]; then
    echo "$2 uses Qt's private API, which ties it to one Qt version:" >&2
    echo "$used" >&2
    exit 1
fi
