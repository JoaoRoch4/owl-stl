#!/usr/bin/env bash
# The "blender" MCP server (.mcp.json): Blender Lab's own, the official one (the
# user, 2026-12-26: "Instala o mcp do blender"), and a Blender with no window
# for it to drive. The first run installs both, in $OWL_BLENDER_HOME
# (~/.local/share/owl-blender); how to use it: scripts/blender.md.
#
#   blender-mcp.sh                          the server, on stdio
#   blender-mcp.sh call [tool ['{json}']]   one tool, or the list of them
#   blender-mcp.sh stop                     ends the Blender it started
#
# stdout is the MCP protocol's: everything else goes to stderr, or to
# blender.log in that folder.
set -euo pipefail

version=5.3.1
sha256=32949925325bb85ee4273ea4c05841aa7abad81c5549c1543409f6824bc182fe
mcp_tag=v1.0.3
mcp_commit=2cea8d566dde07fbac28a61d698909d69724e853

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
home=${OWL_BLENDER_HOME:-$HOME/.local/share/owl-blender}
export BLENDER_MCP_HOST=127.0.0.1 BLENDER_MCP_PORT=${BLENDER_MCP_PORT:-9876}
# Settings and add-ons of its own: never those of a Blender someone uses.
export BLENDER_USER_RESOURCES=$home/user
(umask 077 && mkdir -p "$home")

say() { echo "blender-mcp: $*" >&2; }

# $BLENDER_PATH, or the one from blender.org, which has none for ARM's Linux.
get_blender() {
  if [ -z "${BLENDER_PATH:-}" ]; then
    BLENDER_PATH=$home/blender-$version/blender
    if [ ! -x "$BLENDER_PATH" ]; then
      [ "$(uname -sm)" = "Linux x86_64" ] || {
        say "blender.org has no Blender for $(uname -sm): install one and set BLENDER_PATH"
        exit 1
      }
      say "downloading Blender $version (about 400 MB, once)"
      local archive=$home/blender.tar.xz fresh=$home/fresh
      curl -fsSL --retry 3 -o "$archive" \
        "https://download.blender.org/release/Blender${version%.*}/blender-$version-linux-x64.tar.xz"
      echo "$sha256  $archive" | sha256sum -c --quiet - >&2
      rm -rf "$fresh" && mkdir "$fresh"
      tar -xJf "$archive" -C "$fresh" --strip-components=1
      rm -rf "$home/blender-$version" && mv "$fresh" "$home/blender-$version"
      rm "$archive"
    fi
  fi
  export BLENDER_PATH
}

get_server() {
  local source=$home/mcp-$mcp_tag
  python=$source/venv/bin/python
  [ -f "$source/installed" ] && return
  say "installing Blender Lab's MCP server $mcp_tag"
  rm -rf "$source"
  git clone -q --depth 1 -c advice.detachedHead=false -b "$mcp_tag" \
    https://projects.blender.org/lab/blender_mcp.git "$source" >&2
  # A tag can be moved; a commit can't.
  [ "$(git -C "$source" rev-parse HEAD)" = "$mcp_commit" ] || {
    say "$mcp_tag isn't the commit that was checked"
    exit 1
  }
  python3 -m venv "$source/venv" >&2
  "$source/venv/bin/pip" install -q --disable-pip-version-check \
    -c "$here/blender-mcp.txt" "$source/mcp" >&2
  local package=$source/addon.zip
  "$BLENDER_PATH" --background --command extension build \
    --source-dir "$source/addon/blender_mcp_addon" --output-filepath "$package" >&2
  "$BLENDER_PATH" --background --command extension install-file \
    -r user_default --enable "$package" >&2
  touch "$source/installed"
}

answers() { (exec 3<> "/dev/tcp/$BLENDER_MCP_HOST/$BLENDER_MCP_PORT") 2> /dev/null; }

# It outlives this server, and keeps the scene for the next one.
start_blender() {
  answers && return
  # The add-on opens a port, on this machine alone, and Blender lets none do
  # that without its "online access".
  setsid nice -n 10 "$BLENDER_PATH" --background --online-mode \
    --command blender_mcp \
    --host "$BLENDER_MCP_HOST" --port "$BLENDER_MCP_PORT" \
    < /dev/null > "$home/blender.log" 2>&1 8>&- &
  echo $! > "$home/blender.pid"
  for _ in $(seq 150); do
    answers && return
    kill -0 "$(cat "$home/blender.pid")" 2> /dev/null || break
    sleep 0.2
  done
  say "Blender didn't start:"
  tail -5 "$home/blender.log" >&2
  exit 1
}

if [ "${1:-}" = stop ]; then
  pid=$(cat "$home/blender.pid" 2> /dev/null || true)
  # The number may be another program's by now.
  if [ -n "$pid" ] && grep -qa blender_mcp "/proc/$pid/cmdline" 2> /dev/null; then
    kill "$pid"
  fi
  rm -f "$home/blender.pid"
  exit
fi

# For two sessions that start at once.
exec 8> "$home/lock"
flock 8
get_blender
get_server
start_blender
exec 8>&-

if [ "${1:-}" = call ]; then
  shift
  exec "$python" "$here/blender_call.py" "$@"
fi
exec "$python" -c 'import blmcp; raise SystemExit(blmcp.main())'
