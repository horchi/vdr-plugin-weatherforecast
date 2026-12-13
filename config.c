#include "config.h"

cWeatherforecastConfig::cWeatherforecastConfig() {
    //minutes to wait till next update from openweathermap is fetched
    updateInterval = 30;
    //city to display in menus
    city = "";
    //latitude and longitude of location for the openweathermap query
    lat = 0.0;
    lon = 0.0;
    //OpenWeatherMap API Key (required, free at https://openweathermap.org/price)
    userApiKey = "";
    changed = false;
}

cWeatherforecastConfig::~cWeatherforecastConfig() {
}

bool cWeatherforecastConfig::SetupParse(const char *Name, const char *Value) {
    if      (!strcasecmp(Name, "city"))           city = Value;
    else if (!strcasecmp(Name, "lat"))            lat = atod(Value);
    else if (!strcasecmp(Name, "lon"))            lon = atod(Value);
    else if (!strcasecmp(Name, "userapikey"))     userApiKey = Value;
    else if (!strcasecmp(Name, "updateinterval")) updateInterval = atoi(Value);
    else if (!strcasecmp(Name, "updatefreq"))     ;    // obsolete (forecast.io)
    else return false;
    return true;
}
