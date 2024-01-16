#!/bin/bash

# script directory
script_dir_name=$(dirname "$0")
# File name
filename="$script_dir_name/../src/firmware.h"

# Extract the firmware version
version=$(grep -oP '#define FIRMWARE_VERSION \K\d+' "$filename")

# Extract the firmware architecture
arch=$(grep -oP '#define FIRMWARE_ARCH "\K[^"]+' "$filename")

# Extract the firmware board
board=$(grep -oP '#define FIRMWARE_BOARD "\K[^"]+' "$filename")

# Create the output string
release_filename="firmware_${board}_${arch}_${version}.bin"

source ~/.platformio/penv/bin/activate
pio run
deactivate

cp "$script_dir_name/../.pio/build/dfrobot_firebeetle2_esp32e/firmware.bin" "$script_dir_name/../releases/$release_filename"

