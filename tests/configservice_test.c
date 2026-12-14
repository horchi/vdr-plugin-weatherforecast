#include "../configservice.h"
#include <cassert>
#include <limits>

int main() {
    cServiceWeatherConfigUpdateV1 update;
    assert(ValidWeatherConfigUpdate(update));
    update.apiKey = "";
    assert(ValidWeatherConfigUpdate(update)); // blank unchanged key
    update.replaceApiKey = true;
    assert(!ValidWeatherConfigUpdate(update)); // explicit blank replacement
    update.apiKey = "example123";
    assert(ValidWeatherConfigUpdate(update));
    update.apiKey = "example&lat=0";
    assert(!ValidWeatherConfigUpdate(update));
    update.replaceApiKey = false;
    assert(ValidWeatherConfigUpdate(update)); // unselected field ignored
    update.setInterval = true;
    update.updateInterval = 10;
    assert(ValidWeatherConfigUpdate(update));
    update.updateInterval = 1440;
    assert(ValidWeatherConfigUpdate(update));
    update.updateInterval = 1441;
    assert(!ValidWeatherConfigUpdate(update));
    update.updateInterval = 9;
    assert(!ValidWeatherConfigUpdate(update));
    update.setInterval = false;
    update.setLocation = true;
    update.city = "Hamburg";
    update.latitude = 53.5694f;
    update.longitude = 10.0372f;
    assert(ValidWeatherConfigUpdate(update));
    update.latitude = std::numeric_limits<float>::quiet_NaN();
    assert(!ValidWeatherConfigUpdate(update));
    update.latitude = -90;
    update.longitude = 180;
    assert(ValidWeatherConfigUpdate(update));
    update.longitude = 181;
    assert(!ValidWeatherConfigUpdate(update));
    update.longitude = -180;
    update.city = "line\nbreak";
    assert(!ValidWeatherConfigUpdate(update));
    update.city = std::string("abc\0def", 7);
    assert(!ValidWeatherConfigUpdate(update));
    update.city = std::string(100, 'x');
    assert(!ValidWeatherConfigUpdate(update));
    update.setLocation = false;
    assert(ValidWeatherConfigUpdate(update));
}
