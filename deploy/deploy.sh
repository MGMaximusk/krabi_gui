#!/bin/bash
# Build krabi_gui here and push it to the robot (binary + libslint_cpp.so + start script + service).
#
#   deploy/deploy.sh [user@]robot [--no-build] [--no-service]
#
# Environment:
#   ROBOT_WS     colcon workspace on the robot       (default: ~/krabi_ws)
#   ROBOT_DIR    where the GUI is installed there     (default: ~/krabi_gui_bin)
#   WS           colcon workspace here                (default: the one holding this package)
#   SLINT_PREFIX Slint C++ SDK folder                 (default: ~/opt/slint-cpp/Slint-cpp-*-Linux-*)
#
# The robot must have the same architecture and Ubuntu/ROS as this machine.
# Started with "sh deploy.sh"? Run it again with bash.
[ -n "${BASH_VERSION:-}" ] || exec bash "$0" "$@"
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
WS="${WS:-$(cd "$HERE/../../.." && pwd)}"
ROBOT_DIR="${ROBOT_DIR:-krabi_gui_bin}"
ROBOT_WS="${ROBOT_WS:-krabi_ws}"
BUILD=1
SERVICE=1
HOST=""

for arg in "$@"; do
  case "$arg" in
    --no-build) BUILD=0 ;;
    --no-service) SERVICE=0 ;;
    -h|--help) sed -n '2,13p' "$0"; exit 0 ;;
    *) HOST="$arg" ;;
  esac
done
[ -n "$HOST" ] || { echo "usage: $0 [user@]robot [--no-build] [--no-service]" >&2; exit 2; }

if [ -z "${SLINT_PREFIX:-}" ]; then
  SLINT_PREFIX="$(ls -d "$HOME"/opt/slint-cpp/Slint-cpp-*-Linux-* 2>/dev/null | tail -1 || true)"
fi
[ -d "$SLINT_PREFIX" ] || { echo "Slint SDK not found: set SLINT_PREFIX" >&2; exit 1; }

echo "== Robot: $HOST"
ROBOT_ARCH="$(ssh "$HOST" uname -m)"
if [ "$ROBOT_ARCH" != "$(uname -m)" ]; then
  echo "The robot is $ROBOT_ARCH, this machine is $(uname -m): build on the robot instead." >&2
  exit 1
fi

if [ "$BUILD" = 1 ]; then
  echo "== Build"
  set +u
  source /opt/ros/jazzy/setup.bash
  [ -f "$WS/install/setup.bash" ] && source "$WS/install/setup.bash"
  set -u
  (cd "$WS" && SLINT_PREFIX="$SLINT_PREFIX" colcon build --merge-install --symlink-install \
     --packages-select krabi_gui)
fi

# install/ holds a symlink to the real binary in build/
BIN="$(readlink -f "$WS/install/lib/krabi_gui/krabi_gui")"
LIB="$SLINT_PREFIX/lib/libslint_cpp.so"
[ -x "$BIN" ] || { echo "binary not found: $BIN" >&2; exit 1; }
[ -f "$LIB" ] || { echo "library not found: $LIB" >&2; exit 1; }

echo "== Copy to $HOST:~/$ROBOT_DIR"
ssh "$HOST" "mkdir -p ~/$ROBOT_DIR/lib"
# Copy beside the old one then rename: the running binary can be replaced
rsync -a "$BIN" "$HOST:$ROBOT_DIR/krabi_gui.new"
rsync -a "$LIB" "$HOST:$ROBOT_DIR/lib/"
rsync -a "$HERE/startKrabiGui.sh" "$HOST:$ROBOT_DIR/"
ssh "$HOST" "mv ~/$ROBOT_DIR/krabi_gui.new ~/$ROBOT_DIR/krabi_gui && chmod +x ~/$ROBOT_DIR/krabi_gui ~/$ROBOT_DIR/startKrabiGui.sh"

echo "== Check the libraries on the robot"
# the ROS ones are found once the workspace is sourced, like the start script does
ssh "$HOST" "source /opt/ros/jazzy/setup.bash && source ~/$ROBOT_WS/install/setup.bash \
  && LD_LIBRARY_PATH=\$HOME/$ROBOT_DIR/lib:\$LD_LIBRARY_PATH ldd ~/$ROBOT_DIR/krabi_gui | grep 'not found' || true"

if [ "$SERVICE" = 1 ]; then
  echo "== Service"
  rsync -a "$HERE/krabi_gui.service" "$HOST:/tmp/krabi_gui.service"
  ssh -t "$HOST" "sudo install -m 644 /tmp/krabi_gui.service /etc/systemd/system/krabi_gui.service \
    && sudo systemctl daemon-reload && sudo systemctl enable krabi_gui.service \
    && sudo systemctl restart krabi_gui.service && sleep 2 && systemctl --no-pager status krabi_gui.service | head -12"
fi
echo "== Done"
