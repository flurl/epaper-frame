#ifndef FIRMWARE_H
#define FIRMWARE_H

#define FIRMWARE_VERSION 27
#define FIRMWARE_ARCH "ESP32E"
#define FIRMWARE_BOARD "FIREBEETLE2"

#include <Arduino.h>
#include <WiFiClient.h>
#include <HTTPClient.h>
#include <Update.h>
#include <SD.h>
#include <LCBUrl.h>

#include "constants.h"
#include "helper.h"
#include "downloader.h"
#include "untar.h"

class Firmware {
private:
    bool createFS();

public:
    bool isUpdateAvailable(const String& checkURL, String& updateURL);
    bool upgrade(const String& fwURL);
    bool upgradeFirmwareFromFile(const String &filename);
    String getFirmwareString();
};

#endif