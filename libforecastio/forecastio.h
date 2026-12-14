#ifndef __FORECASTIO_H
#define __FORECASTIO_H

#include <string>
#include "forecasts.h"
#include "forecast.h"
#include "../services.h"
#include "../config.h"

using namespace std;

class cForecastIO : public cThread {
private:
    string forecastFile;
    string language;
    string baseURL;
    cForecast *current;
    cForecasts *hourly;
    cForecasts *daily;
    bool loopActive;
    cCondVar waitCondition;
    cMutex waitMutex;
    bool hasForecastLocation;
    float forecastLat;
    float forecastLon;
    bool ForecastMatchesLocation(void);
    bool ForecastMatchesLocationLocked(void);
    cForecast *GetCurrentForecastLocked(void);
    bool CacheFileValid(int interval);
    bool PublishForecast(const cWeatherforecastConfig &config, string &json, bool fetched);
    string FetchUrl(const string &endpoint, const cWeatherforecastConfig &config);
    string FetchOnlineForecast(const cWeatherforecastConfig &config);
    bool ParseForecast(string &jsonForecast);
    void Action(void);
    void Clear(void);
    void ReadForecastInitial(void);
    void ReadForecast(void);
public:
    cForecastIO(string cacheDir);
    virtual ~cForecastIO(void);
    void Stop(void); 
    void LockForecasts(void) { Lock(); };
    void UnlockForecasts(void) { Unlock(); };
    cForecast *GetCurrentForecast(void);
    cForecasts *GetHourlyForecast(void) { return ForecastMatchesLocation() ? hourly : NULL; };
    cForecasts *GetDailyForecast(void) { return ForecastMatchesLocation() ? daily : NULL; };
    bool SetCurrentWeather(cServiceCurrentWeather *call);
    // Caller holds the forecast lock.
    void SetWeatherForecast(cServiceWeatherForecastV1 *call);
};


#endif //__FORECASTIO_H
