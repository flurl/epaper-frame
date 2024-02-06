#include "firmware.h"

// Firmware::Firmware(String checkURL) : checkURL(checkURL + "arch=" FIRMWARE_ARCH "&board=" FIRMWARE_BOARD "&current_version=" + String(FIRMWARE_VERSION)){};

bool Firmware::isUpdateAvailable(const String &checkURL, String &updateURL) {
    String completeURL = checkURL + "arch=" FIRMWARE_ARCH "&board=" FIRMWARE_BOARD "&current_version=" + String(FIRMWARE_VERSION);
    bool retVal = true;
    HTTPClient client;
    const char *headerKeys[] = {"Location"};
    const int headerKeySize = sizeof(headerKeys) / sizeof(char *);
    LCBUrl url;

    client.begin(completeURL);
    client.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    client.collectHeaders(headerKeys, headerKeySize);
    int httpResponseCode = client.GET(); // Send the actual GET request
    if (httpResponseCode == 404) {
        Serial.println("No update available.");
        retVal = false;
    } else if (httpResponseCode >= 300 && httpResponseCode <= 399) {
        Serial.println("Redirect detected.");
        url.setUrl(checkURL);
        updateURL = url.getScheme() + "://" + url.getHost() + ":" + url.getPort() + client.header("Location");
        Serial.println("New URL: " + updateURL);
        retVal = true;
    } else {
        Serial.print("Error on sending GET request: ");
        Serial.println(httpResponseCode);
        retVal = false;
    }
    // a 'broken pipe' error occurs when the browser sends a request
    // but does not wait for the response and closes the connection.
    // this prevents this
    client.getString();
    client.end();
    return retVal;
}

bool Firmware::upgrade(const String &fwURL) {
    // WiFiClient client;
    Downloader dl;
    String filePath;
    Tar<FS> tar(&SD);

    Serial.println("Removing old tmp dir");
    rmDirRecursivly(constants::TMP_PATH);
    SD.mkdir(constants::TMP_PATH);

    Serial.println(fwURL);
    Serial.printf("Downloading firmware archive from %s\n", fwURL.c_str());

    // the download url should look like:
    // http://HOST.TLD:PORT/firmware/download/BOARD/ARCH/VERSION/
    // first remove the trailing slash
    // Create a mutable copy of the String to remove the last character
    String version = fwURL;
    int lastIndex = version.length() - 1;
    version.remove(lastIndex);
    // now extract the VERSION part after the last slash
    lastIndex = version.lastIndexOf('/');
    version = version.substring(lastIndex + 1);

    filePath = String(constants::TMP_PATH) + "/FW_" + version + ".bin";
    if (!dl.downloadFileInChunks(fwURL, filePath)) {
        Serial.println("Failed to download firmware.");
        return false;
    }
    yield();
    File f = SD.open(filePath);
    tar.open((Stream *)&f);
    tar.dest(const_cast<char *>((String(constants::TMP_PATH) + "/").c_str()));
    tar.extract();

    if (!createFS()) {
        return false;
    }

    Serial.println("Firmware successfully downloaded. Reboot to apply upgrade.");

    return true;
}


bool Firmware::createFS() {
    return copyDirectory((String(constants::TMP_PATH) + "/fw_archive").c_str(), "/");
}


bool Firmware::upgradeFirmwareFromFile(const String &filename) {
    File firmware = SD.open(filename);
    bool retVal = true;
    if (firmware) {
        Serial.println("Firmware " + filename + " found. Starting update.");

        Update.onProgress([](size_t currentBytes, size_t totalBytes) -> void {
            Serial.printf("CALLBACK:  Update process at %d of %d bytes...\n", currentBytes, totalBytes);
        });

        Update.begin(firmware.size(), U_FLASH);
        Update.writeStream(firmware);
        if (Update.end()) {
            Serial.println("Update finished!");
        } else {
            Serial.println("Update error!");
            Serial.println(Update.getError());
            retVal = false;
        }

        firmware.close();
        
    } else {
      Serial.println("Firmware " + filename + " not found.");
      retVal = false;
    }

    return retVal;
}

    String Firmware::getFirmwareString() {
        return FIRMWARE_BOARD "_" FIRMWARE_ARCH "_" + String(FIRMWARE_VERSION);
    }