#include "setup.h"
#include "tools/jsonhelpers.h"

cWeatherforecastSetup::cWeatherforecastSetup() {
    data = ReadWeatherConfig();
    strn0cpy(city, data.city.c_str(), sizeof(city));
    string strLat = FloatToString(data.lat);
    string strLon = FloatToString(data.lon);
    strn0cpy(lat, strLat.c_str(), sizeof(lat));
    strn0cpy(lon, strLon.c_str(), sizeof(lon));
    strn0cpy(userApiKey, data.userApiKey.c_str(), sizeof(userApiKey));
    updateInterval = data.updateInterval;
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
    // Preserve values changed by another settings client while this menu
    // was open. Only apply fields actually edited in this menu.
    cWeatherforecastConfig config = ReadWeatherConfig();
    if (data.city != city) {
        config.city = city;
        SetupStore("city", city);
    }
    if (FloatToString(data.lat) != lat) {
        config.lat = atod(lat);
        SetupStore("lat", lat);
    }
    if (FloatToString(data.lon) != lon) {
        config.lon = atod(lon);
        SetupStore("lon", lon);
    }
    if (data.userApiKey != userApiKey) {
        config.userApiKey = userApiKey;
        SetupStore("userapikey", userApiKey);
    }
    if (data.updateInterval != updateInterval) {
        config.updateInterval = updateInterval;
        SetupStore("updateinterval", updateInterval);
    }
    ApplyWeatherConfig(config);
}
