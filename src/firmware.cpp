#include "firmware.h"

//Firmware::Firmware(String checkURL) : checkURL(checkURL + "arch=" FIRMWARE_ARCH "&board=" FIRMWARE_BOARD "&current_version=" + String(FIRMWARE_VERSION)){};

bool Firmware::isUpdateAvailable(const String& checkURL, String& updateURL) {
    String completeURL = checkURL + "arch=" FIRMWARE_ARCH "&board=" FIRMWARE_BOARD "&current_version=" + String(FIRMWARE_VERSION);
    bool retVal = true;
    HTTPClient client;
    const char* headerKeys[] = {"Location"};
    const int headerKeySize = sizeof(headerKeys) / sizeof(char*);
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
        updateURL =  url.getScheme() + "://" + url.getHost() + ":" + url.getPort() + client.header("Location");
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

bool Firmware::upgrade(const String& fwURL) {
    WiFiClient client;

    httpUpdate.rebootOnUpdate(false);
    Serial.println("Checking for new firmware");
    // t_httpUpdate_return ret = httpUpdate.update(client, "192.168.1.125", 3000, "/firmware/httpUpdateNew.bin");
    t_httpUpdate_return ret = httpUpdate.update(client, fwURL);
    switch (ret) {
    case HTTP_UPDATE_FAILED:
        Serial.printf("HTTP_UPDATE_FAILD Error (%d): %s\n", httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
        return false;

    case HTTP_UPDATE_NO_UPDATES:
        Serial.println("HTTP_UPDATE_NO_UPDATES");
        return false;

    case HTTP_UPDATE_OK:
        Serial.println("HTTP_UPDATE_OK");
        delay(1000); // Wait a second and restart
        // ESP.restart();
        return true;

    default:
        Serial.println("Unexpected return value from httpUpdate.update(): " + String(ret));
        return false;
    }
}


String Firmware::getFirmwareString() {
    return FIRMWARE_BOARD "_" FIRMWARE_ARCH "_" + String(FIRMWARE_VERSION);
}