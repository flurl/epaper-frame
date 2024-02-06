#ifndef HELPER_H
#define HELPER_H

#include "FS.h"
#include "SD.h"

uint8_t readLineFromFile(File& file, String& buffer);
String basename(const String& path);
bool copyFile(const char* sourcePath, const char* destPath);
bool copyDirectory(const char* sourcePath, const char* destPath);
bool rmDirRecursivly(const char *path);

#endif