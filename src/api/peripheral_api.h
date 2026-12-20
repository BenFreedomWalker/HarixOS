#ifndef HARIXOS_PERIPHERAL_API_H
#define HARIXOS_PERIPHERAL_API_H

#include "api_types.h"
#include <Arduino.h>

namespace harixos {
namespace api {

class PeripheralAPI {
public:
  static ApiResult oled(const String &args, Stream &output);
  static void update();
  static ApiResult sd(const String &args, Stream &output);
};

}  // namespace api
}  // namespace harixos

#endif
