#include "setup.h"
#include "tools/jsonhelpers.h"

cWeatherforecastSetup::cWeatherforecastSetup() {
    const cWeatherforecastConfig config = ReadWeatherConfig();
    strn0cpy(city, config.city.c_str(), sizeof(city));
    string strLat = FloatToString(config.lat);
    string strLon = FloatToString(config.lon);
    strn0cpy(lat, strLat.c_str(), sizeof(lat));
    strn0cpy(lon, strLon.c_str(), sizeof(lon));
    strn0cpy(userApiKey, config.userApiKey.c_str(), sizeof(userApiKey));
    updateInterval = config.updateInterval;
    Setup();
}

cWeatherforecastSetup::~cWeatherforecastSetup() {
}


void cWeatherforecastSetup::Setup(void) {
    int current = Current();
    Clear();

    Add(new cMenuEditStrItem(tr("City"), city, sizeof(city), trVDR(FileNameChars)));
    Add(new cMenuEditStrItem(tr("Latitude"), lat, sizeof(lat), trVDR(FileNameChars)));
    Add(new cMenuEditStrItem(tr("Longitude"), lon, sizeof(lon), trVDR(FileNameChars)));
    Add(new cMenuEditStrItem(tr("OpenWeatherMap API Key"), userApiKey, sizeof(userApiKey), trVDR(FileNameChars)));
    Add(new cMenuEditIntItem(tr("Update Interval [min]"), &updateInterval, 10, 1440));

    SetCurrent(Get(current));
    Display();
}

eOSState cWeatherforecastSetup::ProcessKey(eKeys Key) {
    eOSState state = cMenuSetupPage::ProcessKey(Key);
    return state;
}

void cWeatherforecastSetup::Store(void) {
    SetupStore("city", city);
    SetupStore("lat", lat);
    SetupStore("lon", lon);
    SetupStore("userapikey", userApiKey);
    SetupStore("updateinterval", updateInterval);

    cWeatherforecastConfig config = ReadWeatherConfig();
    config.city = city;
    config.lat = atod(lat);
    config.lon = atod(lon);
    config.userApiKey = userApiKey;
    config.updateInterval = updateInterval;
    ApplyWeatherConfig(config);
}
