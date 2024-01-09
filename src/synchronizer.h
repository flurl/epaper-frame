#ifndef SYNCHRONIZER_H
#define SYNCHRONIZER_H

//#include <cstdio>
#include <Arduino.h>
#include <HTTPClient.h>

#include "constants.h"
#include "helper.h"

class Synchronizer {
private:
  String user, password, updatesURL, syncFile, tmpFile;

public:
  Synchronizer(String user, String password, String URL, String syncFile, String tmpfile);
  bool downloadFileInChunks(const String& URL, const String& to);
  bool downloadUpdatesFile();
  bool downloadImage(const String& URL, const String& filename);
  bool deleteImage(const String& filename);
  bool syncFiles();
};

#endif