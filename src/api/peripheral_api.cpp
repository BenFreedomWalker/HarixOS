#include "peripheral_api.h"
#include "../kernel/filesystem/filesystem.h"

#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace harixos {
namespace api {
namespace {

constexpr uint8_t kOledWidth = 96;
constexpr uint8_t kOledHeight = 32;
constexpr uint8_t kDefaultOledAddress = 0x3C;
constexpr uint8_t kDefaultSda = 0;   // D3 on D1 mini
constexpr uint8_t kDefaultScl = 4;   // D2 on D1 mini
constexpr uint8_t kDefaultSdCs = 16; // D0 on D1 mini

Adafruit_SSD1306 display(kOledWidth, kOledHeight, &Wire, -1);
bool oledReady = false;
bool sdReady = false;
uint8_t sdChipSelect = kDefaultSdCs;

bool takeToken(String &input, String &token) {
  input.trim();
  if (input.length() == 0) return false;
  int split = input.indexOf(' ');
  if (split < 0) {
    token = input;
    input = "";
  } else {
    token = input.substring(0, split);
    input = input.substring(split + 1);
  }
  token.trim();
  input.trim();
  return token.length() > 0;
}

bool parseNumber(const String &text, long minValue, long maxValue, long &value) {
  if (text.length() == 0) return false;
  char *end = nullptr;
  value = strtol(text.c_str(), &end, 0);
  return end != text.c_str() && *end == '\0' && value >= minValue && value <= maxValue;
}

bool safeSdPath(const String &path) {
  if (path.length() == 0 || path.length() > 96) return false;
  if (path.indexOf("..") >= 0 || path.indexOf('\\') >= 0) return false;
  return true;
}

ApiResult oledUnavailable() {
  return ApiResult(API_ERROR, "OLED is not initialized; use oled begin first");
}

}  // namespace

ApiResult PeripheralAPI::oled(const String &rawArgs, Stream &output) {
  String args = rawArgs;
  String action;
  if (!takeToken(args, action)) {
    return ApiResult(API_INVALID_ARGUMENT,
      "Usage: oled begin [address] [sda] [scl] | clear | text <x> <y> <text> | pixel <x> <y> | line <x0> <y0> <x1> <y1> | status");
  }
  action.toLowerCase();

  if (action == "begin") {
    String token;
    long address = kDefaultOledAddress;
    long sda = kDefaultSda;
    long scl = kDefaultScl;
    if (takeToken(args, token) && !parseNumber(token, 0x03, 0x77, address))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid I2C address");
    if (takeToken(args, token) && !parseNumber(token, 0, 16, sda))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SDA GPIO");
    if (takeToken(args, token) && !parseNumber(token, 0, 16, scl))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SCL GPIO");
    if (sda == scl) return ApiResult(API_INVALID_ARGUMENT, "SDA and SCL must be different pins");

    Wire.begin(static_cast<uint8_t>(sda), static_cast<uint8_t>(scl));
    if (!display.begin(SSD1306_SWITCHCAPVCC, static_cast<uint8_t>(address))) {
      oledReady = false;
      return ApiResult(API_ERROR, "SSD1306 initialization failed; check address, wiring and power");
    }
    oledReady = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    display.setCursor(0, 0);
    display.println(F("HarixOS"));
    display.println(F("OLED ready"));
    display.display();
    output.printf("SSD1306 ready: 96x32 at 0x%02X, SDA GPIO%u, SCL GPIO%u\r\n",
                  static_cast<unsigned>(address), static_cast<unsigned>(sda), static_cast<unsigned>(scl));
    return ApiResult(API_OK, "OLED initialized");
  }

  if (action == "status") {
    output.printf("OLED: %s (96x32 SSD1306)\r\n", oledReady ? "ready" : "not initialized");
    return ApiResult(API_OK, "OLED status displayed");
  }
  if (!oledReady) return oledUnavailable();

  if (action == "clear") {
    display.clearDisplay();
    display.display();
    return ApiResult(API_OK, "OLED cleared");
  }
  if (action == "text") {
    String sx, sy;
    long x, y;
    if (!takeToken(args, sx) || !takeToken(args, sy) ||
        !parseNumber(sx, 0, 95, x) || !parseNumber(sy, 0, 31, y) || args.length() == 0)
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled text <x 0-95> <y 0-31> <text>");
    display.setCursor(static_cast<int16_t>(x), static_cast<int16_t>(y));
    display.print(args);
    display.display();
    return ApiResult(API_OK, "OLED text drawn");
  }
  if (action == "pixel") {
    String sx, sy;
    long x, y;
    if (!takeToken(args, sx) || !takeToken(args, sy) ||
        !parseNumber(sx, 0, 95, x) || !parseNumber(sy, 0, 31, y))
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled pixel <x> <y>");
    display.drawPixel(static_cast<int16_t>(x), static_cast<int16_t>(y), SSD1306_WHITE);
    display.display();
    return ApiResult(API_OK, "OLED pixel drawn");
  }
  if (action == "line") {
    String values[4];
    long v[4];
    for (uint8_t i = 0; i < 4; ++i) {
      if (!takeToken(args, values[i]) || !parseNumber(values[i], 0, i % 2 == 0 ? 95 : 31, v[i]))
        return ApiResult(API_INVALID_ARGUMENT, "Usage: oled line <x0> <y0> <x1> <y1>");
    }
    display.drawLine(v[0], v[1], v[2], v[3], SSD1306_WHITE);
    display.display();
    return ApiResult(API_OK, "OLED line drawn");
  }
  if (action == "invert") {
    args.toLowerCase();
    if (args == "on") display.invertDisplay(true);
    else if (args == "off") display.invertDisplay(false);
    else return ApiResult(API_INVALID_ARGUMENT, "Usage: oled invert <on|off>");
    return ApiResult(API_OK, "OLED display mode changed");
  }
  return ApiResult(API_INVALID_ARGUMENT, "Unknown OLED action");
}

ApiResult PeripheralAPI::sd(const String &rawArgs, Stream &output) {
  String args = rawArgs;
  String action;
  if (!takeToken(args, action))
    return ApiResult(API_INVALID_ARGUMENT, "Usage: sd mount [/sd] [cs] | sd umount [/sd] | sd info");
  action.toLowerCase();

  if (action == "begin" || action == "mount") {
    String mountPoint = "/sd";
    long cs = kDefaultSdCs;
    String token;
    if (action == "mount" && takeToken(args, token)) {
      if (token.startsWith("/")) mountPoint = token;
      else if (!parseNumber(token, 0, 16, cs))
        return ApiResult(API_INVALID_ARGUMENT, "Expected mount path or chip-select GPIO");
    } else if (action == "begin" && takeToken(args, token) &&
               !parseNumber(token, 0, 16, cs)) {
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SD chip-select GPIO");
    }
    if (!harixos::mountSdFilesystem(mountPoint, static_cast<uint8_t>(cs)))
      return ApiResult(API_ERROR, "SD mount failed; check FAT16/FAT32 card, wiring, or existing mount");
    sdChipSelect = static_cast<uint8_t>(cs);
    sdReady = true;
    output.printf("SD card mounted at %s (CS GPIO%u)\\r\\n",
                  mountPoint.c_str(), static_cast<unsigned>(sdChipSelect));
    return ApiResult(API_OK, "SD card mounted at " + mountPoint);
  }

  if (action == "umount" || action == "unmount" || action == "end") {
    String mountPoint = "/sd";
    String token;
    if (takeToken(args, token)) mountPoint = token;
    if (!harixos::unmountSdFilesystem(mountPoint))
      return ApiResult(API_ERROR, "SD unmount failed; check mount path and mounted state");
    sdReady = false;
    output.printf("SD card unmounted from %s\\r\\n", mountPoint.c_str());
    return ApiResult(API_OK, "SD card unmounted");
  }

  if (action == "status" || action == "info") {
    output.printf("SD card: %s, mount: %s, CS GPIO%u\\r\\n",
                  harixos::isSdMounted() ? "mounted" : "not mounted",
                  harixos::sdMountPath().c_str(), static_cast<unsigned>(sdChipSelect));
    return ApiResult(API_OK, "SD status displayed");
  }

  return ApiResult(API_INVALID_ARGUMENT, "Use mount sd /sd, umount /sd, or sd info; normal file commands work under the mount path");
}include "peripheral_api.h"
#include "../kernel/filesystem/filesystem.h"

#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace harixos {
namespace api {
namespace {

constexpr uint8_t kOledWidth = 96;
constexpr uint8_t kOledHeight = 32;
constexpr uint8_t kDefaultOledAddress = 0x3C;
constexpr uint8_t kDefaultSda = 0;   // D3 on D1 mini
constexpr uint8_t kDefaultScl = 4;   // D2 on D1 mini
constexpr uint8_t kDefaultSdCs = 16; // D0 on D1 mini

Adafruit_SSD1306 display(kOledWidth, kOledHeight, &Wire, -1);
bool oledReady = false;
bool sdReady = false;
uint8_t sdChipSelect = kDefaultSdCs;

bool takeToken(String &input, String &token) {
  input.trim();
  if (input.length() == 0) return false;
  int split = input.indexOf(' ');
  if (split < 0) {
    token = input;
    input = "";
  } else {
    token = input.substring(0, split);
    input = input.substring(split + 1);
  }
  token.trim();
  input.trim();
  return token.length() > 0;
}

bool parseNumber(const String &text, long minValue, long maxValue, long &value) {
  if (text.length() == 0) return false;
  char *end = nullptr;
  value = strtol(text.c_str(), &end, 0);
  return end != text.c_str() && *end == '\0' && value >= minValue && value <= maxValue;
}

bool safeSdPath(const String &path) {
  if (path.length() == 0 || path.length() > 96) return false;
  if (path.indexOf("..") >= 0 || path.indexOf('\\') >= 0) return false;
  return true;
}

ApiResult oledUnavailable() {
  return ApiResult(API_ERROR, "OLED is not initialized; use oled begin first");
}

}  // namespace

ApiResult PeripheralAPI::oled(const String &rawArgs, Stream &output) {
  String args = rawArgs;
  String action;
  if (!takeToken(args, action)) {
    return ApiResult(API_INVALID_ARGUMENT,
      "Usage: oled begin [address] [sda] [scl] | clear | text <x> <y> <text> | pixel <x> <y> | line <x0> <y0> <x1> <y1> | status");
  }
  action.toLowerCase();

  if (action == "begin") {
    String token;
    long address = kDefaultOledAddress;
    long sda = kDefaultSda;
    long scl = kDefaultScl;
    if (takeToken(args, token) && !parseNumber(token, 0x03, 0x77, address))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid I2C address");
    if (takeToken(args, token) && !parseNumber(token, 0, 16, sda))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SDA GPIO");
    if (takeToken(args, token) && !parseNumber(token, 0, 16, scl))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SCL GPIO");
    if (sda == scl) return ApiResult(API_INVALID_ARGUMENT, "SDA and SCL must be different pins");

    Wire.begin(static_cast<uint8_t>(sda), static_cast<uint8_t>(scl));
    if (!display.begin(SSD1306_SWITCHCAPVCC, static_cast<uint8_t>(address))) {
      oledReady = false;
      return ApiResult(API_ERROR, "SSD1306 initialization failed; check address, wiring and power");
    }
    oledReady = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    display.setCursor(0, 0);
    display.println(F("HarixOS"));
    display.println(F("OLED ready"));
    display.display();
    output.printf("SSD1306 ready: 96x32 at 0x%02X, SDA GPIO%u, SCL GPIO%u\r\n",
                  static_cast<unsigned>(address), static_cast<unsigned>(sda), static_cast<unsigned>(scl));
    return ApiResult(API_OK, "OLED initialized");
  }

  if (action == "status") {
    output.printf("OLED: %s (96x32 SSD1306)\r\n", oledReady ? "ready" : "not initialized");
    return ApiResult(API_OK, "OLED status displayed");
  }
  if (!oledReady) return oledUnavailable();

  if (action == "clear") {
    display.clearDisplay();
    display.display();
    return ApiResult(API_OK, "OLED cleared");
  }
  if (action == "text") {
    String sx, sy;
    long x, y;
    if (!takeToken(args, sx) || !takeToken(args, sy) ||
        !parseNumber(sx, 0, 95, x) || !parseNumber(sy, 0, 31, y) || args.length() == 0)
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled text <x 0-95> <y 0-31> <text>");
    display.setCursor(static_cast<int16_t>(x), static_cast<int16_t>(y));
    display.print(args);
    display.display();
    return ApiResult(API_OK, "OLED text drawn");
  }
  if (action == "pixel") {
    String sx, sy;
    long x, y;
    if (!takeToken(args, sx) || !takeToken(args, sy) ||
        !parseNumber(sx, 0, 95, x) || !parseNumber(sy, 0, 31, y))
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled pixel <x> <y>");
    display.drawPixel(static_cast<int16_t>(x), static_cast<int16_t>(y), SSD1306_WHITE);
    display.display();
    return ApiResult(API_OK, "OLED pixel drawn");
  }
  if (action == "line") {
    String values[4];
    long v[4];
    for (uint8_t i = 0; i < 4; ++i) {
      if (!takeToken(args, values[i]) || !parseNumber(values[i], 0, i % 2 == 0 ? 95 : 31, v[i]))
        return ApiResult(API_INVALID_ARGUMENT, "Usage: oled line <x0> <y0> <x1> <y1>");
    }
    display.drawLine(v[0], v[1], v[2], v[3], SSD1306_WHITE);
    display.display();
    return ApiResult(API_OK, "OLED line drawn");
  }
  if (action == "invert") {
    args.toLowerCase();
    if (args == "on") display.invertDisplay(true);
    else if (args == "off") display.invertDisplay(false);
    else return ApiResult(API_INVALID_ARGUMENT, "Usage: oled invert <on|off>");
    return ApiResult(API_OK, "OLED display mode changed");
  }
  return ApiResult(API_INVALID_ARGUMENT, "Unknown OLED action");
}

ApiResult PeripheralAPI::sd(const String &rawArgs, Stream &output) {
  String args = rawArgs;
  String action;
  if (!takeToken(args, action))
    return ApiResult(API_INVALID_ARGUMENT, "Usage: sd begin [cs] | info | ls [path] | cat <path> | write <path> <text> | append <path> <text> | rm <path>");
  action.toLowerCase();

  if (action == "begin" || action == "mount") {
    String token;
    long cs = kDefaultSdCs;
    if (takeToken(args, token) && !parseNumber(token, 0, 16, cs))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SD chip-select GPIO");
    SPI.begin();
    if (!SD.begin(static_cast<uint8_t>(cs))) {
      sdReady = false;
      return ApiResult(API_ERROR, "SD mount failed; check FAT16/FAT32 card, wiring and power");
    }
    sdChipSelect = static_cast<uint8_t>(cs);
    sdReady = true;
    output.printf("SD card mounted (CS GPIO%u)\r\n", static_cast<unsigned>(sdChipSelect));
    return ApiResult(API_OK, "SD card mounted");
  }
  if (action == "status" || action == "info") {
    output.printf("SD card: %s, CS GPIO%u\r\n", sdReady ? "mounted" : "not mounted",
                  static_cast<unsigned>(sdChipSelect));
    return ApiResult(API_OK, "SD status displayed");
  }
  if (!sdReady) return ApiResult(API_ERROR, "SD card is not mounted; use sd begin");

  String path;
  if (action == "ls" || action == "list") {
    if (!takeToken(args, path)) path = "/";
    if (!safeSdPath(path)) return ApiResult(API_INVALID_ARGUMENT, "Invalid SD path");
    File dir = SD.open(path.c_str());
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      return ApiResult(API_ERROR, "Cannot open SD directory");
    }
    File entry = dir.openNextFile();
    while (entry) {
      output.printf("%s%s  %lu bytes\r\n", entry.name(), entry.isDirectory() ? "/" : "",
                    static_cast<unsigned long>(entry.size()));
      entry.close();
      yield();
      entry = dir.openNextFile();
    }
    dir.close();
    return ApiResult(API_OK, "SD directory listed");
  }
  if (!takeToken(args, path) || !safeSdPath(path))
    return ApiResult(API_INVALID_ARGUMENT, "A valid SD path is required");

  if (action == "cat" || action == "read") {
    File file = SD.open(path.c_str(), FILE_READ);
    if (!file) return ApiResult(API_FILE_NOT_FOUND, "SD file not found");
    while (file.available()) {
      output.write(static_cast<uint8_t>(file.read()));
      yield();
    }
    output.println();
    file.close();
    return ApiResult(API_OK, "SD file read");
  }
  if (action == "write" || action == "append") {
    if (args.length() == 0) return ApiResult(API_INVALID_ARGUMENT, "Text content is required");
    if (action == "write") SD.remove(path.c_str());
    File file = SD.open(path.c_str(), FILE_WRITE);
    if (!file) return ApiResult(API_ERROR, "Cannot open SD file for writing");
    size_t written = file.print(args);
    file.close();
    if (written != args.length()) return ApiResult(API_ERROR, "Incomplete SD write");
    return ApiResult(API_OK, "SD file written");
  }
  if (action == "rm" || action == "remove") {
    if (!SD.exists(path.c_str())) return ApiResult(API_FILE_NOT_FOUND, "SD path not found");
    if (!SD.remove(path.c_str())) return ApiResult(API_ERROR, "SD remove failed");
    return ApiResult(API_OK, "SD file removed");
  }
  return ApiResult(API_INVALID_ARGUMENT, "Unknown SD action");
}

}  // namespace api
}  // namespace harixos
