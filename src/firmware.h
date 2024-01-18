#ifndef FIRMWARE_H
#define FIRMWARE_H

#define FIRMWARE_VERSION 13
#define FIRMWARE_ARCH "ESP32E"
#define FIRMWARE_BOARD "FIREBEETLE2"

#include <Arduino.h>
#include <WiFiClient.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <LCBUrl.h>

#include "constants.h"
//#include "helper.h"

class Firmware {
private:
    

public:
    bool isUpdateAvailable(const String& checkURL, String& updateURL);
    bool upgrade(const String& fwURL);
    String getFirmwareString();
};

#endif