#include "config.h"

Config::Config(const String& filename) : filename(filename) {}

void Config::load() {
  minIni ini(this->filename);
  this->username = ini.gets("user", "username");
  this->password = ini.gets("user", "password");
  this->SSID = ini.gets("net", "SSID");
  this->wifiPassword = ini.gets("net", "wifiPassword");
  this->bootIntoSetup = ini.geti("sys", "bootIntoSetup", 1);  // default 1 => first boot goes into setup
  this->autoSyncInterval = ini.geti("sys", "autoSyncInterval", 24);
  this->sleepSeconds = ini.geti("sys", "sleepSeconds", 3600);
}

void Config::save() {
  minIni ini(this->filename);
  ini.put("user", "username", this->username);
  ini.put("user", "password", this->password);
  ini.put("net", "SSID", this->SSID);
  ini.put("net", "wifiPassword", this->wifiPassword);
  ini.put("sys", "bootIntoSetup", this->bootIntoSetup);
  ini.put("sys", "autoSyncInterval", this->autoSyncInterval);
  ini.put("sys", "sleepSeconds", this->sleepSeconds);
}