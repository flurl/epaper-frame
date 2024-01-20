#ifndef CONFIG_H
#define CONFIG_H

#include "Arduino.h"
#include <SD.h>
#include "minIni.h"

class Config {
private:
  String filename; // 8.3 format

public:
  String username = "";
  String password = "";
  String SSID = "";
  String wifiPassword = "";
  uint8_t bootIntoSetup = 0;

  Config(const String& filename);
  void load();
  void save();
  
};

#endif