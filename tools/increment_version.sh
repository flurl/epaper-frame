#!/bin/bash

# script directory
script_dir_name=$(dirname "$0")
# File name
filename="$script_dir_name/../src/firmware.h"

# Extract the current version number
current_version=$(grep -oP '#define FIRMWARE_VERSION \K\d+' "$filename")

# Increment the version number
next_version=$((current_version + 1))

# Replace the old line with the new one
sed -i "s/#define FIRMWARE_VERSION ${current_version}/#define FIRMWARE_VERSION ${next_version}/" "$filename"