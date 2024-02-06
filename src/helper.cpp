#include "helper.h"
uint8_t readLineFromFile(File &file, String &buffer) {
    uint8_t charsRead = 0;
    int c;
    buffer = "";

    // read until a newline character is encountered or end of file is reached
    while ((c = file.read()) != -1) {
        if (((char)c) == '\n')
            break; // if end of line is reached, stop reading
        buffer += (char)c;
        charsRead++;
    }
    return charsRead;
}


String basename(const String &path) {
    String bn;
    int lastIndex = path.lastIndexOf('/');
    if (lastIndex >= 0) {
        bn = path.substring(lastIndex + 1);
    } else {
        bn = path;
    }
    return bn;
}


bool copyFile(const char *sourcePath, const char *destPath) {
    Serial.printf("Copying file %s to %s\n", sourcePath, destPath);
    File sourceFile = SD.open(sourcePath, FILE_READ);
    File destFile = SD.open(destPath, FILE_WRITE);

    if (!sourceFile || !destFile) {
        Serial.println("Failed to open files");
        return false;
    }

    uint8_t buffer[512];
    size_t bytesRead;

    while ((bytesRead = sourceFile.read(buffer, sizeof(buffer))) > 0) {
        destFile.write(buffer, bytesRead);
    }

    sourceFile.close();
    destFile.close();

    return true;
}


bool copyDirectory(const char *sourcePath, const char *destPath) {
    Serial.printf("Copying directory %s to %s\n", sourcePath, destPath);
    File sourceDir = SD.open(sourcePath, FILE_READ);

    if (!sourceDir) {
        Serial.println("Failed to open source directory");
        return false;
    }

    if (!SD.mkdir(destPath)) {
        Serial.println("Failed to create destination directory");
        return false;
    }

    while (true) {
        File entry = sourceDir.openNextFile();
        if (!entry) {
            break;
        }

        String dest = String(destPath) + "/" + entry.name();
        String source = String(sourcePath) + "/" + entry.name();

        if (entry.isDirectory()) {
            copyDirectory(source.c_str(), dest.c_str());
        } else {
            copyFile(source.c_str(), dest.c_str());
        }

        entry.close();
    }

    sourceDir.close();
    return true;
}


bool rmDirRecursivly(const char *path) {
    Serial.println("recursivly deleting " + String(path));
    File dir = SD.open(path);
    if (!dir) {
        Serial.println("Failed to open directory");
        return false;
    }

    while (true) {
        File entry = dir.openNextFile();
        if (!entry) {
            break;
        }

        String entryPath = String(path) + "/" + entry.name();
        if (entry.isDirectory()) {
            rmDirRecursivly(entryPath.c_str());
        } else {
            Serial.println(String("Removing file ") + entryPath);
            if (!SD.remove(entryPath)) {
                Serial.println("Failed to delete file");
                return false;
            }
        }

        entry.close();
    }

    dir.close();

    Serial.println("Removing directory " + String(path));
    if (!SD.rmdir(path)) {
        Serial.println("Failed to delete directory");
        return false;
    }

    return true;
}