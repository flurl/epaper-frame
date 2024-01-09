#include "helper.h"
uint8_t readLineFromFile(File& file, String& buffer) {
  uint8_t charsRead = 0;
  int c;
  buffer = "";

  // read until a newline character is encountered or end of file is reached
  while ((c = file.read()) != -1) {
    if (((char)c) == '\n') break;  // if end of line is reached, stop reading
    buffer += (char)c;
    charsRead++;
  }
  return charsRead;
}


String basename(const String& path) {
  String bn;
  int lastIndex = path.lastIndexOf('/');
  if (lastIndex >= 0) {
    bn = path.substring(lastIndex + 1);
  } else {
    bn = path;
  }
  return bn;
}