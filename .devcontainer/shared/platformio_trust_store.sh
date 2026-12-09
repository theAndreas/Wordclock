#!/bin/sh
# Appends the container's trust store to every certifi bundle under ~/.platformio and in the
# tool environment.
#
# The tool environment's is handled at build time, but a `uv run` after uv.lock changed can
# replace certifi there, and the platform packages build a second virtual environment under
# ~/.platformio at first use, which lives in a volume rather than in the image. Without this,
# a download from either fails behind a TLS-intercepting proxy with CERTIFICATE_VERIFY_FAILED -
# on a URL curl and git fetch without complaint, because PlatformIO hands requests its own
# bundle and ignores REQUESTS_CA_BUNDLE.
#
# Idempotent: the marker keeps a restart from appending the same certificates again, and the
# image's build sets it too. A bundle is replaced rather than written into, so a directory the
# user owns is enough (wordclock-tool-env takes the environment's, under another uid). One in a
# directory it cannot write is named and skipped, rather than failing the start.
set -e

MARKER='# wordclock-devcontainer: container trust store appended'
STORE=/etc/ssl/certs/ca-certificates.crt

[ -r "$STORE" ] || exit 0

for root in "$HOME/.platformio" /opt/wordclock-env; do
    [ -d "$root" ] && find "$root" -name cacert.pem -type f 2>/dev/null
done | while read -r bundle; do
    grep -qF "$MARKER" "$bundle" && continue
    dir=$(dirname "$bundle")
    if [ ! -w "$dir" ]; then
        echo "platformio-trust-store: $dir is not writable, $bundle left as it is" >&2
        continue
    fi

    new=$(mktemp "$dir/.cacert.XXXXXX")
    { cat "$bundle"; printf '\n%s\n' "$MARKER"; cat "$STORE"; } > "$new"
    chmod 0644 "$new"
    mv -f "$new" "$bundle"
    echo "trust store appended to $bundle"
done
