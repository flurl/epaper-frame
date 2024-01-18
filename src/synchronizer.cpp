#include "synchronizer.h"


Synchronizer::Synchronizer(String user, String password, String URL, String syncFile, String tmpFile)
  : user(user), password(password), updatesURL(URL), syncFile(syncFile), tmpFile(tmpFile) {}

bool Synchronizer::downloadFileInChunks(const String& URL, const String& to) {
  const int CHUNK_SIZE = 1024;
  char buffer[CHUNK_SIZE];
  bool success = true;
  HTTPClient http;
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
      //Serial.println("Chunk received");
      if (file.write((const uint8_t*)buffer, len)) {
        //Serial.println("Chunk written");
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


bool Synchronizer::downloadUpdatesFile() {
  uint32_t lastSync = 0;
  String line;
  File f = SD.open(this->syncFile);
  if (f) {
    // the first line is the last sync timestamp
    if (readLineFromFile(f, line)) {
      lastSync = line.toInt();
      Serial.print("last TS found: ");
      Serial.println(lastSync);
    } else {
      Serial.println("No last TS found in file");
    }
    f.close();
  } else {
    Serial.print(this->syncFile);
    Serial.println(" not found.");
  }

  SD.remove(this->tmpFile);

  if (downloadFileInChunks(this->updatesURL + "since=" + lastSync, this->tmpFile)) {
    // the download apparently was successfull
    SD.remove(this->syncFile);
    SD.rename(this->tmpFile, this->syncFile);
    return true;
  } else {
    SD.remove(this->tmpFile);
    return false;
  }

  
}


bool Synchronizer::downloadImage(const String& URL, const String& filename) {
  Serial.println("Downloading " + URL + " to " + filename);
  return downloadFileInChunks(URL, filename);
}


bool Synchronizer::deleteImage(const String& filename) {
  Serial.println("Deleting " + filename);
  return SD.remove(filename);
}


bool Synchronizer::syncFiles() {
  String line;
  //String basename;
  File f = SD.open(this->syncFile);
  if (!f) {
    Serial.print(this->syncFile);
    Serial.println(" not found.");
    return false;
  } else {
    // the first line should always exist,
    // as it's the timestamp of the last sync
    if (!readLineFromFile(f, line)) {
      return false;
    }
    // the next lines should be the modified files
    // since the last sync. Where the form should be:
    // S FILENAME1
    // S FILENAME2
    // S FILENAME3
    // and so on. S could be either U for a new or updated file
    // or D for a deleted file
    while ((readLineFromFile(f, line)) != 0) {
      if (line.startsWith("U")) {
        line.remove(0, 2);
        downloadImage(line, String(constants::IMAGES_PATH) + "/" + basename(line));
      } else if (line.startsWith("D")) {
        line.remove(0, 2);
        deleteImage(String(constants::IMAGES_PATH) + "/" + basename(line));
      } else {
        Serial.println("Unknown line in update file.");
        return false;
      }
      delay(1);
    }
    f.close();
  }

  return true;
}
