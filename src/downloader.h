#ifndef DOWNLOADER_H
#define DOWNLOADER_H

// #include <cstdio>
#include <Arduino.h>
#include <HTTPClient.h>
#include <SD.h>

class Downloader {
private:
    String user, password = "";

public:
    Downloader() = default;
    Downloader(String user, String password);
    bool downloadFileInChunks(const String &URL, const String &to);
};

#endif