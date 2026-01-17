#define DEBUG 1

#if DEBUG
#define PRINTS(s)             \
    do {                      \
        Serial.println(F(s)); \
    } while (false)
#define PRINT(s, v)           \
    do {                      \
        Serial.println(F(s)); \
        Serial.println(v);    \
    } while (false)
#else
#define PRINTS(s)
#define PRINT(s, v)
#endif

#include <Arduino.h>
// uncomment next line to use HSPI for EPD (and VSPI for SD), e.g. with Waveshare ESP32 Driver Board
// #define USE_HSPI_FOR_EPD
// alternately uncomment next line to use HSPI for SD (and VSPI for EPD), e.g. with Waveshare ESP32 Driver Board
// #define USE_HSPI_FOR_SD

// base class GxEPD2_GFX can be used to pass references or pointers to the display instance as parameter, uses ~1.2k more code
// enable or disable GxEPD2_GFX base class
#define ENABLE_GxEPD2_GFX 0

// uncomment next line to use class GFX of library GFX_Root instead of Adafruit_GFX
// #include <GFX.h>
// Note: if you use this with ENABLE_GxEPD2_GFX 1:
//       uncomment it in GxEPD2_GFX.h too, or add #include <GFX.h> before any #include <GxEPD2_GFX.h>

// #include <GxEPD2_BW.h>
// #include <GxEPD2_3C.h>
#include <Fonts/FreeMonoBold9pt7b.h>
#include <GxEPD2_7C.h>

#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include "qrcode.h"
#include <ArduinoJson.h>
// #include <ESPAsyncWebSrv.h>
#include <ESPAsyncWebServer.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClient.h>
// needed for WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
#include "soc/rtc_cntl_reg.h"
#include "soc/soc.h"

#include "config.h"
#include "constants.h"
#include "firmware.h"
#include "helper.h"
#include "synchronizer.h"

#define SD_CS 26       // adapted to my wiring
#define PIN_SENSE_V 34 // pin used for sensing battery voltage
#define PIN_SETUP 27
#define PIN_SETUP_2 13
#define PIN_PERIPHERALS_POWER 14

#define STATE_OK (1 << 0)
#define STATE_INIT (1 << 1)
#define STATE_SD_ERROR (1 << 2)
#define STATE_REFRESHING_DISPLAY (1 << 3)
#define STATE_LOW_BATTERY (1 << 4)
#define STATE_SETUP (1 << 5)
#define STATE_WIFI_ERROR (1 << 6)
#define STATE_FIRMWARE_UPGRADE_IN_PROGRESS (1 << 7)

// select the display class and display driver class in the following file (new style):
// don't forget to modify or override EPD_CS if needed
#include "GxEPD2_display_selection_new_style.h"

// Minimum operating voltage x 100
const uint16_t BATTERY_THRESHOLD = 320;

/******************
 * Forward declarations
 *******************/

// function declaration with default parameter
// note that BMP bitmaps are drawn at physical position in physical orientation of the screen
void drawBitmapFromSD(const char *filename, int16_t x, int16_t y, bool with_color = true);

// bitmap drawing using buffered graphics, e.g. for small bitmaps or for GxEPD2_154c
// draws BMP bitmap according to set orientation
// partial_update selects refresh mode (not effective for GxEPD2_154c)
// overwrite = true does not clear buffer before drawing, use only if buffer is full height
void drawBitmapFromSD_Buffered(const char *filename, int16_t x, int16_t y, bool with_color = true, bool partial_update = false, bool overwrite = false);

uint16_t read16(File &f);
uint32_t read32(File &f);


typedef uint8_t status_t;
status_t state = STATE_INIT;

// set to 1 to force always entering setup state
const uint8_t FORCE_SETUP = 0;

// Create an instance of the web server
AsyncWebServer server(80);

String nextImage("");

bool syncTriggered = false;
bool firmwareUpgradeTriggered = false;

// BE AWARE:
// as long as the ESP is connected via USB
// and the Serial Port is open,
// the variable is not stored.
// And a reset clears it also
RTC_DATA_ATTR unsigned int bootCounter = 0;


Config cfg(constants::CONFIG_FILE);


/*********************
 * forward declarations
 **********************/
int16_t getImagesCount();
uint16_t getBatteryVolt();
void doFirmwareUpgrade();
String getImageByIndex(uint16_t idx);
void startSync(AsyncWebServerRequest *request);
void getState(AsyncWebServerRequest *request);
void showNewImage();
void printQRBlock(uint16_t x, uint16_t y, uint8_t size, uint16_t col);
void showSetupScreen();
bool doSync();
void hibernate();
void initializeSystem();
void enableWifi();


/*****************************
 * MARK: HTTP handlers
 *****************************/

void serveRoot(AsyncWebServerRequest *request) {
    request->redirect("/html/setup.html");
}


void disableSetupMode(AsyncWebServerRequest *request) {
    state &= ~STATE_SETUP;
    request->send(200);
    return;
}


void getImagesCountHandler(AsyncWebServerRequest *request) {
    Serial.println("getImagesCountHandler");
    request->send(200, "text/plain", String(getImagesCount()));
}


void getImages(AsyncWebServerRequest *request) {
    Serial.println("Initializing SD card...");
    if (!SD.begin(SD_CS)) {
        state |= STATE_SD_ERROR;
        request->send(405);
        return;
    }
    DynamicJsonDocument doc(1024);
    JsonArray images = doc.to<JsonArray>();
    File root = SD.open(constants::IMAGES_PATH);
    if (root) {
        if (root.isDirectory()) {
            File file = root.openNextFile();
            while (file) {
                images.add(String(file.name()));
                file.close();
                file = root.openNextFile();
            }
            // Serial.println("no more files...");
        } else {
        } // Serial.print("Not a directory");
    } else {
    } // Serial.print("failed to open root directory");

    String json;
    serializeJson(doc, json);
    AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
    request->send(response);
}


void deleteImage(AsyncWebServerRequest *request) {
    if (request->hasParam("image_name")) {
        String fileName = request->getParam("image_name")->value();
        // Serial.print("Filename: ");
        // Serial.println(fileName);
        //  Delete a file
        if (SD.remove(constants::IMAGES_PATH + String("/") + fileName)) {
            // Serial.println("File deleted successfully");
            request->send(200);
            return;
        } else {
            // Serial.println("File deletion failed");
        }
    }
    request->send(405);
}


void showImage(AsyncWebServerRequest *request) {
    if (request->hasParam("image_name")) {

        nextImage = request->getParam("image_name")->value();
        // Serial.print("Filename: ");
        // Serial.println(nextImage);
        request->send(200);
        return;
    }
    request->send(405);
}


// handles uploads
void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
    String logmessage = "Client:" + request->client()->remoteIP().toString() + " " + request->url();
    // Serial.println(logmessage);

    if (!index) {
        logmessage = "Upload Start: " + String(filename);
        // open the file on first call and store the file handle in the request object
        request->_tempFile = SD.open(constants::IMAGES_PATH + String("/") + String(filename), "w");
        // Serial.println(logmessage);
    }

    if (len) {
        // stream the incoming chunk to the opened file
        request->_tempFile.write(data, len);
        logmessage = "Writing file: " + String(filename) + " index=" + String(index) + " len=" + String(len);
        // Serial.println(logmessage);
    }

    if (final) {
        logmessage = "Upload Complete: " + String(filename) + ",size: " + String(index + len);
        // close the file handle as the upload is now done
        request->_tempFile.close();
        // Serial.println(logmessage);
        request->redirect("/");
    }
}


void getBattery(AsyncWebServerRequest *request) {
    Serial.println("getBattery");
    request->send(200, "text/plain", String(getBatteryVolt()));
}


void getConfigValue(AsyncWebServerRequest *request) {
    if (!request->hasParam("conf_name")) {
        request->send(405);
        return;
    }
    auto confName = request->getParam("conf_name")->value();
    String value = "";
    if (confName == "username") {
        value = cfg.username;
    } else if (confName == "password") {
        value = cfg.password;
    } else if (confName == "SSID") {
        value = cfg.SSID;
    } else if (confName == "wifiPassword") {
        value = cfg.wifiPassword;
    } else if (confName == "autoSyncInterval") {
        value = cfg.autoSyncInterval;
    } else if (confName == "sleepSeconds") {
        value = cfg.sleepSeconds;
    } else {
        request->send(405);
        return;
    }
    request->send(200, "text/plain", value);
    return;
}


void setConfigValue(AsyncWebServerRequest *request) {
    if (!request->hasParam("conf_name") || !request->hasParam("conf_value")) {
        request->send(405);
        return;
    }
    auto confName = request->getParam("conf_name")->value();
    auto value = request->getParam("conf_value")->value();
    if (confName == "username") {
        cfg.username = value;
    } else if (confName == "password") {
        cfg.password = value;
    } else if (confName == "SSID") {
        cfg.SSID = value;
    } else if (confName == "wifiPassword") {
        cfg.wifiPassword = value;
    } else if (confName == "autoSyncInterval") {
        cfg.autoSyncInterval = String(value).toInt();
    } else if (confName == "sleepSeconds") {
        cfg.sleepSeconds = String(value).toInt();
    } else {
        request->send(405);
        return;
    }
    cfg.save();
    request->send(200, "text/plain", value);
    return;
}


void upgradeFirmware(AsyncWebServerRequest *request) {
    firmwareUpgradeTriggered = true;
    request->send(200);
}


void checkNewFirmwareAvailable(AsyncWebServerRequest *request) {
    String updateURL = "";
    Firmware fw;
    if (fw.isUpdateAvailable(constants::FW_UPDATES_URL, updateURL)) {
        request->send(200, "text/plain", updateURL);
    } else {
        request->send(404);
    }
}


void getFirmwareVersion(AsyncWebServerRequest *request) {
    Firmware fw;
    request->send(200, "text/plain", fw.getFirmwareString());
}


void restart(AsyncWebServerRequest *request) {
    bool bootIntoSetup = false;
    if (request->hasParam("boot_into_setup")) {
        bootIntoSetup = (request->getParam("boot_into_setup")->value() == "1");
    }
    if (bootIntoSetup) {
        cfg.bootIntoSetup = 1;
        cfg.save();
    }
    request->send(200);
    ESP.restart();
}

// MARK: setup and loop
void setup() {
    WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // disable brownout detector
    pinMode(PIN_SENSE_V, INPUT);
    pinMode(PIN_SETUP, INPUT_PULLUP);
    pinMode(PIN_SETUP_2, INPUT_PULLUP);
    pinMode(PIN_PERIPHERALS_POWER, OUTPUT);
    digitalWrite(PIN_PERIPHERALS_POWER, HIGH);
    Serial.begin(115200);

    initializeSystem();

    cfg.load();

    if (digitalRead(PIN_SETUP) == LOW || digitalRead(PIN_SETUP_2) == LOW || cfg.bootIntoSetup == 1) {
        Serial.println("Entering setup state");
        state |= STATE_SETUP;
        if (cfg.bootIntoSetup == 1) {
            cfg.bootIntoSetup = 0;
            cfg.save();
        }
    }

    if (FORCE_SETUP) {
        state |= STATE_SETUP;
    }

    if ((state & STATE_SETUP)) {
        enableWifi();
    }

    // display.init(115200, true, 2, false); // USE THIS for Waveshare boards with "clever" reset circuit, 2ms reset pulse
    display.init(0, true, 2, false); // USE THIS for Waveshare boards with "clever" reset circuit, 2ms reset pulse

    delay(1000);
    Serial.println("Startup finished");

    bootCounter++;
    Serial.printf("Boot counter: %d\n", bootCounter);
    if (cfg.autoSyncInterval && bootCounter >= cfg.autoSyncInterval) {
        enableWifi();
        if (!(state & STATE_WIFI_ERROR)) {
            doSync();
        }
        bootCounter = 0;
    }

    if (state == STATE_INIT) {
        // if no error occured, set state to OK
        state = STATE_OK;
    } else {
        // otherwise just unset INIT in state
        state &= ~(STATE_INIT);
    }

    Serial.print("State after init: ");
    Serial.println(state);


    if ((state & STATE_SETUP)) {
        showSetupScreen();
    }
    // when in OK or WIFI_ERROR (we don't care if we have network access just for displaying images) state, show a new image
    else if ((state == STATE_OK || state == STATE_WIFI_ERROR)) {
        showNewImage();
    }
}


void loop(void) {

    if (getBatteryVolt() < BATTERY_THRESHOLD) {
        state |= STATE_LOW_BATTERY;
        nextImage = constants::LOW_BATTERY_IMG;
    }

    // nextImage = "/sys/images/test.bmp";

    if (!nextImage.equals("")) {
        drawBitmapFromSD_Buffered(nextImage.c_str(), 0, 0);
        Serial.println("Image drawing finished");
        nextImage = "";
    }

    if (syncTriggered) {
        syncTriggered = false;
        doSync();
    }

    if (firmwareUpgradeTriggered) {
        firmwareUpgradeTriggered = false;
        doFirmwareUpgrade();
    }

    // only go into sleep mode,
    // when we are not in SETUP
    if (!(state & STATE_SETUP)) {
        hibernate();
    }
}

/***************
 * MARK: function implementations
 ****************/

// returns the measured voltage x 100
// the firebeetle ADC returns ~2450 for the battery at 4.2V
uint16_t getBatteryVolt() {
    uint16_t reading = analogRead(PIN_SENSE_V);
    reading = map(reading, 0, 2450, 0, 420);
    return reading;
}


int16_t getImagesCount() {
    int16_t count = 0;
    /*if (!SD.begin(SD_CS)) {
      state = STATE_SD_ERROR;
      return -1;
    }*/
    File root = SD.open(constants::IMAGES_PATH);
    if (root) {
        if (root.isDirectory()) {
            File file = root.openNextFile();
            while (file) {
                count++;
                file = root.openNextFile();
            }
            // Serial.println("no more files...");
        } else {
        } // Serial.print("Not a directory");
    } else {
    } // Serial.print("failed to open root directory");
    Serial.print(count);
    Serial.println(" images found");
    return count;
}


void doFirmwareUpgrade() {
    String updateURL = "";
    Firmware fw;
    if (fw.isUpdateAvailable(constants::FW_UPDATES_URL, updateURL)) {
        state |= STATE_FIRMWARE_UPGRADE_IN_PROGRESS;
        fw.upgrade(updateURL);
        state &= ~STATE_FIRMWARE_UPGRADE_IN_PROGRESS;
    };
}


String getImageByIndex(uint16_t idx) {
    int16_t count = 0;
    File root = SD.open(constants::IMAGES_PATH);
    if (root) {
        if (root.isDirectory()) {
            File file = root.openNextFile();
            while (file) {
                if (count == idx) {
                    return String(file.name());
                }
                count++;
                file = root.openNextFile();
            }
            // Serial.println("no more files...");
        } else {
        } // Serial.print("Not a directory");
    } else {
    } // Serial.print("failed to open root directory");
    return "";
}


void startSync(AsyncWebServerRequest *request) {
    syncTriggered = true;
    request->send(200);
}


void getState(AsyncWebServerRequest *request) {
    request->send(200, "text/plain", String(state));
}


void showNewImage() {
    uint16_t imagesCount = getImagesCount();
    if (imagesCount > 0) {
        long randImgNr = random(0, imagesCount);
        nextImage = constants::IMAGES_PATH + String("/") + getImageByIndex(randImgNr);
    }
}


void printQRBlock(uint16_t x, uint16_t y, uint8_t size, uint16_t col)
// Draw a square block of size pixels. Drawing individual pixels as this is faster
// that line segments and much faster that a filled rectangle.
{
    for (uint8_t i = 0; i < size; i++)
        for (uint8_t j = 0; j < size; j++)
            display.drawPixel(x + i, y + j, col);
}


void showSetupScreen() {
    QRCode QR;

    String text = "";
    String qrData = "";

    const uint8_t MSG_BUF_SIZE = 100;
    char mesg[MSG_BUF_SIZE] = {'\0'}; // Serial input message buffer

    const uint8_t QR_VERSION = 3;
    const uint8_t QR_QUIET_ZONE = 4; // quiet zone all around

    uint8_t QRData[qrcode_getBufferSize(QR_VERSION)];
    uint8_t blockSize;
    uint16_t qrPixelSize;
    // uint8_t page = 0;

    uint16_t qrX0 = 0;
    uint16_t qrY0 = 0;

    String updateURL = "";
    Firmware fw;

    text += "AP SSID: ";
    text += WiFi.softAPSSID();
    text += "\nAP IP: ";
    text += WiFi.softAPIP().toString();

    if (WiFi.status() == WL_CONNECTED) {
        text += "\nSSID: ";
        text += WiFi.SSID();
        text += "\nIP: ";
        text += WiFi.localIP().toString();
    }

    text += "\nFirmware: " + fw.getFirmwareString();
    if (fw.isUpdateAvailable(constants::FW_UPDATES_URL, updateURL)) {
        text += "Update available.";
    }

    qrData += "WIFI:T:nopass;S:\"" + WiFi.softAPSSID() + "\";;";
    qrcode_initText(&QR, QRData, QR_VERSION, ECC_LOW, qrData.c_str());
    PRINT("\n\nQR Size: ", QR.size);
    PRINT("\nLocation: ", qrX0);
    PRINT(",", qrY0);
    PRINT("\nDisplay Height: ", display.height());

    blockSize = (display.height() - (2 * QR_QUIET_ZONE)) / (QR.size * 2);
    PRINT("\nBlock Size: ", blockSize);
    qrPixelSize = blockSize * QR.size;
    qrX0 = display.height() / 2 - qrPixelSize / 2;
    qrY0 = display.width() / 10;

    Serial.print(F("\nGenerating QRCode Image - "));
    Serial.print(mesg);

    display.setRotation(3);
    display.setFont(&FreeMonoBold9pt7b);
    display.setTextColor(GxEPD_BLACK);
    int16_t tbx, tby;
    uint16_t tbw, tbh;
    display.getTextBounds(text.c_str(), 0, 0, &tbx, &tby, &tbw, &tbh);
    // center the bounding box by transposition of the origin:
    uint16_t textX0 = 0; // qrPixelSize - tbx;
    uint16_t textY0 = ((display.height() - qrPixelSize)) - tby;
    display.setFullWindow();

    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);
        display.setCursor(textX0, textY0);
        display.print(text.c_str());

        // page++;
        //  Space all around
        display.fillRect(qrX0, qrY0,
                         qrX0 + QR.size + (2 * QR_QUIET_ZONE), qrY0 + QR.size + (2 * QR_QUIET_ZONE),
                         GxEPD_WHITE);

        // For each vertical module
        for (uint8_t y = 0; y < QR.size; y++) {
            // Eor each horizontal module
            for (uint8_t x = 0; x < QR.size; x++) {
                if (qrcode_getModule(&QR, x, y))
                    printQRBlock(qrX0 + (x * blockSize) + QR_QUIET_ZONE,
                                 qrY0 + (y * blockSize) + QR_QUIET_ZONE,
                                 blockSize,
                                 (qrcode_getModule(&QR, x, y)) ? GxEPD_BLACK : GxEPD_WHITE);
            }
        }
    } while (display.nextPage());
}


bool doSync() {
    Synchronizer synchronizer(cfg.username, cfg.password, constants::UPDATES_URL, constants::SYNC_FILE, constants::TMP_FILE);
    if (synchronizer.downloadUpdatesFile()) {
        synchronizer.syncFiles();
        Serial.println("Sync finished");
    } else {
        Serial.println("Error while getting updates file");
        return false;
    }
    return true;
}


void hibernate() {
    digitalWrite(PIN_PERIPHERALS_POWER, LOW);
    if (state & STATE_LOW_BATTERY) {
        Serial.println("Battery critically low, hibernating...");
        // switch off everything that might consume power
        esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
        esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
        esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_OFF);
        esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_OFF);
        esp_sleep_pd_config(ESP_PD_DOMAIN_VDDSDIO, ESP_PD_OPTION_OFF);
        // esp_sleep_pd_config(ESP_PD_DOMAIN_CPU, ESP_PD_OPTION_OFF);

        // disable all wakeup sources
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    } else {
        Serial.print("Entering deep sleep for ");
        Serial.print(cfg.sleepSeconds * 1000000ULL);
        Serial.println("s");
        esp_sleep_enable_timer_wakeup(cfg.sleepSeconds * 1000000ULL);
    }
    esp_deep_sleep_start();
}


void initializeSystem() {

    Serial.println("Booting e-paper frame:");
    Serial.println("Board: " FIRMWARE_BOARD);
    Serial.println("Architecture: " FIRMWARE_ARCH);
    Serial.print("Version: ");
    Serial.println(FIRMWARE_VERSION);

    Serial.println("Initializing SD card…");
    if (!SD.begin(SD_CS)) {
        state |= STATE_SD_ERROR;
        Serial.println("SD initialization failed! Halting system.");
        while (true) {
        }
    }

    Serial.println("Checking if firmware update file available...");
    if (SD.exists(constants::FW_UPDATES_FILE)) {
        Serial.println("Firmware file found. Starting upgrade...");
        Firmware fw;
        if (fw.upgradeFirmwareFromFile(constants::FW_UPDATES_FILE)) {
            Serial.println("Upgrade successful. Deleting firmware update file and restarting system.");
            SD.remove(constants::FW_UPDATES_FILE);
            ESP.restart();
        } else {
            Serial.println("Firmware upgrade failed! Halting system.");
            while (true) {
            }
        }
    }

    Serial.println("Checking filesystem…");
    if (!SD.exists(constants::IMAGES_PATH)) {
        Serial.println("Creating images directory…");
        if (!SD.mkdir(constants::IMAGES_PATH)) {
            Serial.println("Creating images directory failed! Halting system.");
            while (true) {
            }
        }
    }

    if (!SD.exists(constants::SYSTEM_PATH)) {
        Serial.println("sys directory not found! Halting system.");
        while (true) {
        }
    }

    if (!SD.exists(constants::CONFIG_FILE)) {
        Serial.println("Creating default config and enabling setup mode…");
        File cfgFile = SD.open(constants::CONFIG_FILE, FILE_WRITE);
        cfgFile.close();
        cfg.save();
        state |= STATE_SETUP;
    }
}


void enableWifi() {
    char ssid[15];
    uint64_t chipid = ESP.getEfuseMac(); // The chip ID is essentially its MAC address (length: 6 bytes).
    uint16_t chip = (uint16_t)(chipid >> 32);
    snprintf(ssid, 15, "ESP32-%04X", chip);

    WiFi.mode(WIFI_AP_STA);
    Serial.print("Creating AP ");
    Serial.println(ssid);
    WiFi.softAP(ssid);
    Serial.print("AP Created with IP ");
    Serial.println(WiFi.softAPIP());

    if (strcmp(cfg.SSID.c_str(), "") != 0) {
        // Connect to Wi-Fi
        uint8_t retryCounter = 0;
        WiFi.begin(cfg.SSID, cfg.wifiPassword);
        while (WiFi.status() != WL_CONNECTED) {
            delay(1000);
            yield();
            Serial.println("Connecting to WiFi...");
            if (++retryCounter >= 3) {
                state |= STATE_WIFI_ERROR;
                break;
            }
        }
    } else {
        Serial.println("No WiFi configured.");
        state |= STATE_WIFI_ERROR;
    }

    // Print the IP address
    Serial.print("Connected to WiFi. IP address: ");
    Serial.println(WiFi.localIP());

    // TODO: why is this needed?
    // delay(1000);

    server.on("/", HTTP_GET, serveRoot);
    server.on("/get_state", HTTP_GET, getState);
    server.on("/get_battery", HTTP_GET, getBattery);
    server.on("/disable_setup_mode", HTTP_GET, disableSetupMode);
    server.on("/get_images", HTTP_GET, getImages);
    server.on("/get_image_count", HTTP_GET, getImagesCountHandler);
    server.on("/delete_image", HTTP_GET, deleteImage);
    server.on("/show_image", HTTP_GET, showImage);
    server.on("/sync", HTTP_GET, startSync);
    server.on("/get_conf_val", HTTP_GET, getConfigValue);
    server.on("/set_conf_val", HTTP_GET, setConfigValue);
    server.on("/upgrade_firmware", HTTP_GET, upgradeFirmware);
    server.on("/firmware_check", HTTP_GET, checkNewFirmwareAvailable);
    server.on("/get_firmware_version", HTTP_GET, getFirmwareVersion);
    server.on("/restart", HTTP_GET, restart);
    // run handleUpload function when any file is uploaded
    server.on(
        "/upload_image", HTTP_POST, [](AsyncWebServerRequest *request) { request->send(200); },
        handleUpload);
    server.serveStatic("/images/", SD, constants::IMAGES_PATH);
    server.serveStatic("/html/", SD, constants::HTML_PATH);
    server.onNotFound([](AsyncWebServerRequest *request) {
        Serial.printf("❌ 404 NOT FOUND: %s\n", request->url().c_str());
        request->send(404, "text/plain", "Not found");
    });
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
    server.begin();
}


/****************************
 * e-paper stuff from here on
 *****************************/

// static const uint16_t input_buffer_pixels = 20; // may affect performance
static const uint16_t input_buffer_pixels = 800; // may affect performance

static const uint16_t max_row_width = 1448;     // for up to 6" display 1448x1072
static const uint16_t max_palette_pixels = 256; // for depth <= 8

uint8_t input_buffer[3 * input_buffer_pixels];        // up to depth 24
uint8_t output_row_mono_buffer[max_row_width / 8];    // buffer for at least one row of b/w bits
uint8_t output_row_color_buffer[max_row_width / 8];   // buffer for at least one row of color bits
uint8_t mono_palette_buffer[max_palette_pixels / 8];  // palette buffer for depth <= 8 b/w
uint8_t color_palette_buffer[max_palette_pixels / 8]; // palette buffer for depth <= 8 c/w
uint16_t rgb_palette_buffer[max_palette_pixels];      // palette buffer for depth <= 8 for buffered graphics, needed for 7-color display

void drawBitmapFromSD_Buffered(const char *filename, int16_t x, int16_t y, bool with_color, bool partial_update, bool overwrite) {
    File file;
    bool valid = false; // valid format to be handled
    bool flip = true;   // bitmap is stored bottom-to-top
    bool has_multicolors = (display.epd2.panel == GxEPD2::ACeP565) || (display.epd2.panel == GxEPD2::GDEY073D46);
    // uint32_t startTime = millis();
    if ((x >= display.width()) || (y >= display.height()))
        return;
    Serial.println();
    Serial.print("Loading image '");
    Serial.print(filename);
    Serial.println('\'');
#if defined(ESP32)
    file = SD.open(String("/") + filename, FILE_READ);
    if (!file) {
        Serial.print("File not found");
        return;
    }
#else
    file = SD.open(filename);
    if (!file) {
        Serial.print("File not found");
        return;
    }
#endif
    // Parse BMP header
    if (read16(file) == 0x4D42) // BMP signature
    {
        uint32_t fileSize = read32(file);
        (void)fileSize; // unused
        uint32_t creatorBytes = read32(file);
        (void)creatorBytes;                  // unused
        uint32_t imageOffset = read32(file); // Start of image data
        uint32_t headerSize = read32(file);
        (void)headerSize; // unused
        uint32_t width = read32(file);
        int32_t height = (int32_t)read32(file);
        uint16_t planes = read16(file);
        uint16_t depth = read16(file); // bits per pixel
        uint32_t format = read32(file);
        if ((planes == 1) && ((format == 0) || (format == 3))) // uncompressed is handled, 565 also
        {
            // Serial.print("File size: "); //Serial.println(fileSize);
            // Serial.print("Image Offset: "); //Serial.println(imageOffset);
            // Serial.print("Header size: "); //Serial.println(headerSize);
            // Serial.print("Bit Depth: "); //Serial.println(depth);
            // Serial.print("Image size: ");
            // Serial.print(width);
            // Serial.print('x');
            // Serial.println(height);
            //  BMP rows are padded (if needed) to 4-byte boundary
            uint32_t rowSize = (width * depth / 8 + 3) & ~3;
            if (depth < 8)
                rowSize = ((width * depth + 8 - depth) / 8 + 3) & ~3;
            if (height < 0) {
                height = -height;
                flip = false;
            }
            uint16_t w = width;
            uint16_t h = height;
            if ((x + w - 1) >= display.width())
                w = display.width() - x;
            if ((y + h - 1) >= display.height())
                h = display.height() - y;
            // if (w <= max_row_width) // handle with direct drawing
            {
                valid = true;
                uint8_t bitmask = 0xFF;
                uint8_t bitshift = 8 - depth;
                uint16_t red, green, blue;
                bool whitish = false;
                bool colored = false;
                if (depth == 1)
                    with_color = false;
                if (depth <= 8) {
                    if (depth < 8)
                        bitmask >>= depth;
                    // file.seek(54); //palette is always @ 54https://www.aliexpress.com/p/order/index.html?spm=a2g0o.tm1000003199.headerAcount.2.369c79c9dqMObt
                    file.seek(imageOffset - (4 << depth)); // 54 for regular, diff for colorsimportant
                    for (uint16_t pn = 0; pn < (1 << depth); pn++) {
                        blue = file.read();
                        green = file.read();
                        red = file.read();
                        file.read();
                        whitish = with_color ? ((red > 0x80) && (green > 0x80) && (blue > 0x80)) : ((red + green + blue) > 3 * 0x80); // whitish
                        colored = (red > 0xF0) || ((green > 0xF0) && (blue > 0xF0));                                                  // reddish or yellowish?
                        if (0 == pn % 8)
                            mono_palette_buffer[pn / 8] = 0;
                        mono_palette_buffer[pn / 8] |= whitish << pn % 8;
                        if (0 == pn % 8)
                            color_palette_buffer[pn / 8] = 0;
                        color_palette_buffer[pn / 8] |= colored << pn % 8;
                        rgb_palette_buffer[pn] = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | ((blue & 0xF8) >> 3);
                    }
                }
                if (partial_update)
                    display.setPartialWindow(x, y, w, h);
                else
                    display.setFullWindow();
                display.firstPage();
                do {
                    // if (!overwrite) display.fillScreen(GxEPD_WHITE);
                    uint32_t rowPosition = flip ? imageOffset + (height - h) * rowSize : imageOffset;
                    for (uint16_t row = 0; row < h; row++, rowPosition += rowSize) // for each line
                    {
                        uint32_t in_remain = rowSize;
                        uint32_t in_idx = 0;
                        uint32_t in_bytes = 0;
                        uint8_t in_byte = 0; // for depth <= 8
                        uint8_t in_bits = 0; // for depth <= 8
                        uint16_t color = GxEPD_WHITE;
                        file.seek(rowPosition);
                        for (uint16_t col = 0; col < w; col++) // for each pixel
                        {
                            // Time to read more pixel data?
                            if (in_idx >= in_bytes) // ok, exact match for 24bit also (size IS multiple of 3)
                            {
                                in_bytes = file.read(input_buffer, in_remain > sizeof(input_buffer) ? sizeof(input_buffer) : in_remain);
                                in_remain -= in_bytes;
                                in_idx = 0;
                            }
                            switch (depth) {
                            case 32:
                                blue = input_buffer[in_idx++];
                                green = input_buffer[in_idx++];
                                red = input_buffer[in_idx++];
                                in_idx++;                                                                                                     // skip alpha
                                whitish = with_color ? ((red > 0x80) && (green > 0x80) && (blue > 0x80)) : ((red + green + blue) > 3 * 0x80); // whitish
                                colored = (red > 0xF0) || ((green > 0xF0) && (blue > 0xF0));                                                  // reddish or yellowish?
                                color = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | ((blue & 0xF8) >> 3);
                                break;
                            case 24:
                                blue = input_buffer[in_idx++];
                                green = input_buffer[in_idx++];
                                red = input_buffer[in_idx++];
                                whitish = with_color ? ((red > 0x80) && (green > 0x80) && (blue > 0x80)) : ((red + green + blue) > 3 * 0x80); // whitish
                                colored = (red > 0xF0) || ((green > 0xF0) && (blue > 0xF0));                                                  // reddish or yellowish?
                                color = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | ((blue & 0xF8) >> 3);
                                break;
                            case 16: {
                                uint8_t lsb = input_buffer[in_idx++];
                                uint8_t msb = input_buffer[in_idx++];
                                if (format == 0) // 555
                                {
                                    blue = (lsb & 0x1F) << 3;
                                    green = ((msb & 0x03) << 6) | ((lsb & 0xE0) >> 2);
                                    red = (msb & 0x7C) << 1;
                                    color = ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | ((blue & 0xF8) >> 3);
                                } else // 565
                                {
                                    blue = (lsb & 0x1F) << 3;
                                    green = ((msb & 0x07) << 5) | ((lsb & 0xE0) >> 3);
                                    red = (msb & 0xF8);
                                    color = (msb << 8) | lsb;
                                }
                                whitish = with_color ? ((red > 0x80) && (green > 0x80) && (blue > 0x80)) : ((red + green + blue) > 3 * 0x80); // whitish
                                colored = (red > 0xF0) || ((green > 0xF0) && (blue > 0xF0));                                                  // reddish or yellowish?
                            } break;
                            case 1:
                            case 2:
                            case 4:
                            case 8: {
                                if (0 == in_bits) {
                                    in_byte = input_buffer[in_idx++];
                                    in_bits = 8;
                                }
                                uint16_t pn = (in_byte >> bitshift) & bitmask;
                                whitish = mono_palette_buffer[pn / 8] & (0x1 << pn % 8);
                                colored = color_palette_buffer[pn / 8] & (0x1 << pn % 8);
                                in_byte <<= depth;
                                in_bits -= depth;
                                color = rgb_palette_buffer[pn];
                            } break;
                            }
                            if (with_color && has_multicolors) {
                                // keep color
                            } else if (whitish) {
                                color = GxEPD_WHITE;
                            } else if (colored && with_color) {
                                color = GxEPD_COLORED;
                            } else {
                                color = GxEPD_BLACK;
                            }
                            uint16_t yrow = y + (flip ? h - row - 1 : row);
                            display.drawPixel(x + col, yrow, color);
                        } // end pixel
                    } // end line
                      // Serial.print("page loaded in "); //Serial.print(millis() - startTime); //Serial.println(" ms");
                } while (display.nextPage());
                // Serial.print("loaded in "); //Serial.print(millis() - startTime); //Serial.println(" ms");
            }
        }
    }
    file.close();
    if (!valid) {
        // Serial.println("bitmap format not handled.");
    }
}

uint16_t read16(File &f) {
    // BMP data is stored little-endian, same as Arduino.
    uint16_t result;
    ((uint8_t *)&result)[0] = f.read(); // LSB
    ((uint8_t *)&result)[1] = f.read(); // MSB
    return result;
}

uint32_t read32(File &f) {
    // BMP data is stored little-endian, same as Arduino.
    uint32_t result;
    ((uint8_t *)&result)[0] = f.read(); // LSB
    ((uint8_t *)&result)[1] = f.read();
    ((uint8_t *)&result)[2] = f.read();
    ((uint8_t *)&result)[3] = f.read(); // MSB
    return result;
}