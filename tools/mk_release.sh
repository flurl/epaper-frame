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

tmp_dir="$script_dir_name/tmp"

archive_dir="$tmp_dir/fw_archive"

source ~/.platformio/penv/bin/activate
pio run
deactivate

rm -R "$archive_dir" 
rm "$tmp_dir/archive.tar"
mkdir -p "$archive_dir"


cp "$script_dir_name/../.pio/build/dfrobot_firebeetle2_esp32e/firmware.bin" "$archive_dir"

rsync -a  \
    --exclude='/images' \
    --exclude='/sys/config.cfg' \
    --exclude='/sys/latest_sync.txt' \
    --exclude='/sys/tmp' \
     "$script_dir_name/../sd_card_fat32/" "$archive_dir"

#cd "$script_dir_name/tmp/"
tar cf "$script_dir_name/tmp/archive.tar" -C "$archive_dir/.." fw_archive

cp "$archive_dir/../archive.tar" "$script_dir_name/../releases/$release_filename"

