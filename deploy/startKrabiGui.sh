#!/bin/bash
# Started by krabi_gui.service on the robot. Lives next to the krabi_gui binary.
DIR="$(dirname "$(readlink -f "$0")")"

source /opt/ros/jazzy/setup.bash
source "${KRABI_WS:-$HOME/krabi_ws}/install/setup.bash"

# libslint_cpp.so is shipped beside the binary
export LD_LIBRARY_PATH="$DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# No desktop on the robot: draw straight on the screen (DRM/KMS)
export SLINT_BACKEND="${SLINT_BACKEND:-linuxkms-software}"
# export SLINT_KMS_ROTATION=90   # if the screen is turned

exec "$DIR/krabi_gui" "$@"
