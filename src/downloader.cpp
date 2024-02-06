#include "downloader.h"

Downloader::Downloader(String user, String password)
  : user(user), password(password) {}



bool Downloader::downloadFileInChunks(const String &URL, const String &to) {
    const int CHUNK_SIZE = 1024;
    char buffer[CHUNK_SIZE];
    bool success = true;
    HTTPClient http;

    SD.remove(to);

    http.begin(URL);
    http.setAuthorization(user.c_str(), password.c_str());
    int httpCode = http.GET();
    if (httpCode == HTTP_CODE_OK) {
        int len = http.getStreamPtr()->readBytes(buffer, sizeof(buffer));
        while (len > 0) {
            File file = SD.open(to, FILE_APPEND);
            if (!file) {
                Serial.println("Failed to open tmp file for writing");
                success = false;
                break;
            }
            // Serial.println("Chunk received");
            if (file.write((const uint8_t *)buffer, len)) {
                // Serial.println("Chunk written");
            } else {
                Serial.println("Write failed");
                success = false;
                break;
            }
            file.close();

            // Read the next chunk
            len = http.getStreamPtr()->readBytes(buffer, sizeof(buffer));
            delay(1);
        }
    } else {
        Serial.print("HTTP request to sync server failed with status ");
        Serial.println(httpCode);
        success = false;
    }
    http.end();

    return success;
}