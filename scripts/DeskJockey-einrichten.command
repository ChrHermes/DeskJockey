#!/bin/sh
set -eu
DJ_PROJECT_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
export PYTHONPATH="$DJ_PROJECT_ROOT/bridge"
exec "$DJ_PROJECT_ROOT/.venv/bin/python" -m app.setup_helper "$@"
