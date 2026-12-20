#include "peripheral_api.h"
#include "../kernel/filesystem/filesystem.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace harixos {
namespace api {
namespace {

constexpr uint8_t kDefaultOledAddress = 0x3C;
constexpr uint8_t kDefaultSda = 0;   // D3 on D1 mini
constexpr uint8_t kDefaultScl = 4;   // D2 on D1 mini
constexpr uint8_t kDefaultSdCs = 16; // D0 on D1 mini

Adafruit_SSD1306 *display = nullptr;
uint8_t oledWidth = 128, oledHeight = 32;
bool oledReady = false;
bool oledMonitorEnabled = false;
uint32_t oledMonitorLastUpdate = 0;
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


ApiResult oledUnavailable() {
  return ApiResult(API_ERROR, "OLED is not initialized; use oled begin first");
}

void printOledHelp(Stream &output) {
  output.println(F("OLED commands:"));
  output.println(F("  oled help"));
  output.println(F("  oled begin [width] [height] [address] [sda] [scl]"));
  output.println(F("    Supported sizes: 128 32, 96 32, 128 64"));
  output.println(F("    Defaults: 128 32, address 0x3C, SDA GPIO0, SCL GPIO4"));
  output.println(F("  oled clear"));
  output.println(F("  oled text <x> <y> <text>"));
  output.println(F("  oled pixel <x> <y>"));
  output.println(F("  oled line <x0> <y0> <x1> <y1>"));
  output.println(F("  oled invert <on|off>"));
  output.println(F("  oled status"));
  output.println(F("  oled monitor [on|off]"));
}

}  // namespace

ApiResult PeripheralAPI::oled(const String &rawArgs, Stream &output) {
  String args = rawArgs;
  String action;
  if (!takeToken(args, action)) {
    printOledHelp(output);
    return ApiResult(API_OK, "OLED help displayed");
  }
  action.toLowerCase();
  if (action == "help") {
    printOledHelp(output);
    return ApiResult(API_OK, "OLED help displayed");
  }

  if (action == "begin") {
    String token;
    long width = 128, height = 32;
    long address = kDefaultOledAddress;
    long sda = kDefaultSda, scl = kDefaultScl;
    if (takeToken(args, token) && !parseNumber(token, 1, 128, width))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid OLED width");
    if (takeToken(args, token) && !parseNumber(token, 1, 64, height))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid OLED height");
    if (!((width == 128 && height == 32) || (width == 96 && height == 32) ||
          (width == 128 && height == 64)))
      return ApiResult(API_INVALID_ARGUMENT, "Supported OLED sizes: 128 32, 96 32, 128 64");
    if (takeToken(args, token) && !parseNumber(token, 0x03, 0x77, address))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid I2C address");
    if (takeToken(args, token) && !parseNumber(token, 0, 16, sda))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SDA GPIO");
    if (takeToken(args, token) && !parseNumber(token, 0, 16, scl))
      return ApiResult(API_INVALID_ARGUMENT, "Invalid SCL GPIO");
    if (sda == scl) return ApiResult(API_INVALID_ARGUMENT, "SDA and SCL must be different pins");

    Wire.begin(static_cast<uint8_t>(sda), static_cast<uint8_t>(scl));
    delete display;
    display = new Adafruit_SSD1306(static_cast<uint8_t>(width), static_cast<uint8_t>(height), &Wire, -1);
    oledReady = false;
    if (!display || !display->begin(SSD1306_SWITCHCAPVCC, static_cast<uint8_t>(address))) {
      delete display;
      display = nullptr;
      return ApiResult(API_ERROR, "SSD1306 initialization failed; check address, wiring and power");
    }
    oledWidth = static_cast<uint8_t>(width);
    oledHeight = static_cast<uint8_t>(height);
    oledReady = true;
    display->clearDisplay();
    display->setTextSize(1);
    display->setTextColor(SSD1306_WHITE);
    display->setTextWrap(false);
    display->setCursor(0, 0);
    display->println(F("HarixOS"));
    display->println(F("OLED ready"));
    display->display();
    output.printf("SSD1306 ready: %ux%u at 0x%02X, SDA GPIO%u, SCL GPIO%u\r\n",
                  static_cast<unsigned>(oledWidth), static_cast<unsigned>(oledHeight),
                  static_cast<unsigned>(address), static_cast<unsigned>(sda), static_cast<unsigned>(scl));
    return ApiResult(API_OK, "OLED initialized");
  }

  if (action == "monitor") {
    args.toLowerCase();
    if (args == "off" || args == "stop") {
      oledMonitorEnabled = false;
      if (oledReady) { display->clearDisplay(); display->display(); }
      return ApiResult(API_OK, "OLED monitor stopped");
    }
    if (args.length() != 0 && args != "on")
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled monitor [on|off]");
    if (!oledReady) return oledUnavailable();
    oledMonitorEnabled = true;
    oledMonitorLastUpdate = 0;
    return ApiResult(API_OK, "OLED live monitor started; use oled monitor off to stop");
  }

  if (action == "status") {
    output.printf("OLED: %s", oledReady ? "ready" : "not initialized");
    if (oledReady) output.printf(" (%ux%u SSD1306)", static_cast<unsigned>(oledWidth), static_cast<unsigned>(oledHeight));
    output.println();
    return ApiResult(API_OK, "OLED status displayed");
  }
  if (!oledReady) return oledUnavailable();

  if (action == "clear") {
    display->clearDisplay();
    display->display();
    return ApiResult(API_OK, "OLED cleared");
  }
  if (action == "text") {
    String sx, sy;
    long x, y;
    if (!takeToken(args, sx) || !takeToken(args, sy) ||
        !parseNumber(sx, 0, oledWidth - 1, x) || !parseNumber(sy, 0, oledHeight - 1, y) || args.length() == 0)
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled text <x> <y> <text> (limits depend on selected size)");
    display->setCursor(static_cast<int16_t>(x), static_cast<int16_t>(y));
    display->print(args);
    display->display();
    return ApiResult(API_OK, "OLED text drawn");
  }
  if (action == "pixel") {
    String sx, sy;
    long x, y;
    if (!takeToken(args, sx) || !takeToken(args, sy) ||
        !parseNumber(sx, 0, oledWidth - 1, x) || !parseNumber(sy, 0, oledHeight - 1, y))
      return ApiResult(API_INVALID_ARGUMENT, "Usage: oled pixel <x> <y> (limits depend on selected size)");
    display->drawPixel(static_cast<int16_t>(x), static_cast<int16_t>(y), SSD1306_WHITE);
    display->display();
    return ApiResult(API_OK, "OLED pixel drawn");
  }
  if (action == "line") {
    String values[4];
    long v[4];
    for (uint8_t i = 0; i < 4; ++i) {
      if (!takeToken(args, values[i]) || !parseNumber(values[i], 0, i % 2 == 0 ? oledWidth - 1 : oledHeight - 1, v[i]))
        return ApiResult(API_INVALID_ARGUMENT, "Usage: oled line <x0> <y0> <x1> <y1>");
    }
    display->drawLine(v[0], v[1], v[2], v[3], SSD1306_WHITE);
    display->display();
    return ApiResult(API_OK, "OLED line drawn");
  }
  if (action == "invert") {
    args.toLowerCase();
    if (args == "on") display->invertDisplay(true);
    else if (args == "off") display->invertDisplay(false);
    else return ApiResult(API_INVALID_ARGUMENT, "Usage: oled invert <on|off>");
    return ApiResult(API_OK, "OLED display mode changed");
  }
  return ApiResult(API_INVALID_ARGUMENT, "Unknown OLED action");
}

void PeripheralAPI::update() {
  if (!oledMonitorEnabled || !oledReady || !display) return;
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - oledMonitorLastUpdate) < 1000) return;
  oledMonitorLastUpdate = now;

  const uint32_t uptime = now / 1000;
  char uptimeText[16];
  snprintf(uptimeText, sizeof(uptimeText), "%02lu:%02lu:%02lu",
           static_cast<unsigned long>(uptime / 3600),
           static_cast<unsigned long>((uptime / 60) % 60),
           static_cast<unsigned long>(uptime % 60));

  display->clearDisplay();
  display->setTextSize(1);
  display->setTextColor(SSD1306_WHITE);
  display->setTextWrap(false);
  display->setCursor(0, 0);
  display->print(F("HarixOS  LIVE"));
  display->setCursor(0, 8);
  display->printf("CPU: %u MHz", static_cast<unsigned>(ESP.getCpuFreqMHz()));
  display->setCursor(0, 16);
  display->printf("RAM: %lu B", static_cast<unsigned long>(ESP.getFreeHeap()));
  display->setCursor(0, 24);
  display->print(F("UP: "));
  display->print(uptimeText);
  display->display();
}

ApiResult PeripheralAPI::sd(const String &rawArgs, Stream &output) {
  String args = rawArgs;
  String action;
  if (!takeToken(args, action))
    return ApiResult(API_INVALID_ARGUMENT, "Usage: mount sd [/sd] | umount [/sd] | sd info");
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
    output.printf("SD card mounted at %s (CS GPIO%u)\r\n",
                  mountPoint.c_str(), static_cast<unsigned>(sdChipSelect));
    return ApiResult(API_OK, "SD card mounted at " + mountPoint);
  }

  if (action == "umount" || action == "unmount" || action == "end") {
    String mountPoint = "/sd";
    String token;
    if (takeToken(args, token)) mountPoint = token;
    if (!harixos::unmountSdFilesystem(mountPoint))
      return ApiResult(API_ERROR, "SD unmount failed; check mount path and mounted state");
    output.printf("SD card unmounted from %s\r\n", mountPoint.c_str());
    return ApiResult(API_OK, "SD card unmounted");
  }

  if (action == "status" || action == "info") {
    output.printf("SD card: %s, mount: %s, CS GPIO%u\r\n",
                  harixos::isSdMounted() ? "mounted" : "not mounted",
                  harixos::sdMountPath().c_str(), static_cast<unsigned>(sdChipSelect));
    return ApiResult(API_OK, "SD status displayed");
  }

  return ApiResult(API_INVALID_ARGUMENT, "Use mount sd /sd, umount /sd, or sd info; use normal filesystem commands under the mount path");
}

}  // namespace api
}  // namespace harixos
