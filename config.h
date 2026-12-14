#ifndef __WEATHERFORECAST_CONFIG_H
#define __WEATHERFORECAST_CONFIG_H

#include <string>
#include <vdr/plugin.h>

using namespace std;

class cWeatherforecastConfig {
private:
public:
    cWeatherforecastConfig();
    ~cWeatherforecastConfig();
    bool SetupParse(const char *Name, const char *Value);
    int updateInterval;         // minutes
    string city;
    float lat;
    float lon;
    string userApiKey;
    bool changed;               // location or API key changed in setup -> fetch again
};
// Protect configuration copies shared by VDR's main thread and the weather worker.
extern cWeatherforecastConfig weatherConfig;
extern cMutex weatherConfigMutex;
cWeatherforecastConfig ReadWeatherConfig(void);
void ApplyWeatherConfig(const cWeatherforecastConfig &config);
bool SameWeatherSource(const cWeatherforecastConfig &a, const cWeatherforecastConfig &b);
#endif //__WEATHERFORECAST_CONFIG_H
