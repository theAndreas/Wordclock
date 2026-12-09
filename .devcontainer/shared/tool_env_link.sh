#!/bin/sh
# Links the workspace's .venv to the image's tool environment, so that `uv run` there uses the
# environment the image built - the one on PATH, with the proxy's certificates in its certifi -
# rather than making a second one beside it. Puts the image's uv on PATH if the container has
# none of its own, and gives the environment's directories to the user if the image's owner is
# not them.
#
# A link rather than UV_PROJECT_ENVIRONMENT: that variable names the environment of every uv
# project in the container, the Python servers other features install included, and they synced
# themselves into it until neither they nor this repository's tools were whole.
#
# Run from the workspace, as a postCreateCommand is. A .venv that is a directory is somebody's
# own and is left alone, with a note.
set -e

TOOLS=/opt/wordclock-env
UV=/opt/uv-pip/bin

# Only now, when every feature is installed: the image keeps its uv off PATH, because a feature
# that brings its own uv with the configuration it needs installs neither when it finds one.
if ! command -v uv >/dev/null 2>&1 && [ -x "$UV/uv" ]; then
    if sudo -n ln -sf "$UV/uv" "$UV/uvx" /usr/local/bin/ 2>/dev/null; then
        echo "wordclock-tool-env: uv on PATH from $UV"
    else
        echo "wordclock-tool-env: no uv on PATH and no sudo to link $UV/uv; call it by its path" >&2
    fi
fi

[ -d "$TOOLS" ] || exit 0

# The image gives the environment to vscode as uid 1000. On a Linux host with another uid, the
# dev container CLI moves vscode to that uid and re-owns its home, but not /opt: the environment
# then belongs to nobody in the container, and neither `uv run` after uv.lock changed nor
# platformio-trust-store can write to it. The directories are enough, as both replace a file
# rather than write into it; a file's owner changed copies the whole file into the container's
# layer, some 400 MB for all of them. Once, when the container is created.
if [ ! -w "$TOOLS" ]; then
    uid=$(id -u)
    gid=$(id -g)
    sudo -n find "$TOOLS" -type d -exec chown "$uid:$gid" {} + 2>/dev/null || true
    if [ -w "$TOOLS" ]; then
        echo "wordclock-tool-env: the directories of $TOOLS given to uid $uid"
    else
        echo "wordclock-tool-env: $TOOLS is not writable and no sudo to take it; uv run cannot sync it" >&2
    fi
fi

# By the feature's own source rather than by pyproject.toml's name, which is the template's.
if [ ! -f .devcontainer/shared/tool_env_link.sh ]; then
    echo "wordclock-tool-env: not run from the Wordclock workspace; .venv left as it is" >&2
    exit 0
fi

if [ -L .venv ] || [ ! -e .venv ]; then
    ln -sfn "$TOOLS" .venv
    echo "wordclock-tool-env: .venv links to $TOOLS"
else
    echo "wordclock-tool-env: .venv is a directory of its own, so uv run uses it rather than $TOOLS" >&2
fi
