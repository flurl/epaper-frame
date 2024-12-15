#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <Arduino.h>

// define your own namespace to hold constants
namespace constants {

constexpr const char* SYSTEM_PATH{ "/sys" };
constexpr const char* CONFIG_FILE{ "/sys/config.cfg" };
constexpr const char* HTML_PATH{ "/sys/html" };
constexpr const char* TMP_PATH{ "/sys/tmp" };
constexpr const char* IMAGES_PATH{ "/images" };
constexpr const char* LOW_BATTERY_IMG{ "/sys/images/bb4.bmp" };

// firmware updates
//constexpr const char* FW_UPDATES_URL{ "http://10.0.0.254:8321/firmware/check?" };
constexpr const char* FW_UPDATES_URL{ "http://variframe.die-flomis.family/firmware/check?" };
constexpr const char* FW_UPDATES_FILE{ "/firmware.bin" };


//  where to get the file with updates from
//constexpr const char* UPDATES_URL{ "http://10.0.0.254:8321/images/updates?" };
constexpr const char* UPDATES_URL{ "http://variframe.die-flomis.family/images/updates?" };
constexpr const char* SYNC_FILE{ "/sys/latest_sync.txt" };
constexpr const char* TMP_FILE{ "/sys/latest_sync.part" };

}
#endif