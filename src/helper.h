#ifndef HELPER_H
#define HELPER_H

#include "FS.h"
#include "SD.h"

uint8_t readLineFromFile(File& file, String& buffer);
String basename(const String& path);

#endif