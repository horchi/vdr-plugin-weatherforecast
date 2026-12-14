#include <vdr/plugin.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <map>
#include <utility>
#include <cmath>
#include <jansson.h>
#include "../config.h"
#include "../tools/curlfuncs.h"
#include "../tools/filesystem.h"
#include "forecastio.h"

using namespace std;
extern cWeatherforecastConfig weatherConfig;

//***************************************************************************
// OpenWeatherMap (free API Key: https://openweathermap.org/price)
//   /data/2.5/weather   current weather
//   /data/2.5/forecast  5 days in 3 hour steps (https://openweathermap.org/forecast5)
// both responses are cached together as {"weather":{...},"forecast":{...}}
//***************************************************************************

static const int stepPeriod = 3 * 3600;          // period of the forecast steps
static const int currentPeriod = 2 * 3600;       // current weather is valid +/- 1h

cForecastIO::cForecastIO(string cacheDir) {
    forecastFile = *cString::sprintf("%s/%s", cacheDir.c_str(), "weather.json");
    string osdLanguage = Setup.OSDLanguage;
    language = osdLanguage.substr(0,2);
    if (language.empty())
        language = "en";
    baseURL = "https://api.openweathermap.org/data/2.5";
    current = NULL;
    hourly = NULL;
    daily = NULL;
    loopActive = false;
    hasForecastLocation = false;
    forecastLat = forecastLon = 0;
}

cForecastIO::~cForecastIO() {
    Clear();
}

/*****************************************************************
* PUBLIC FUNCTIONS
*****************************************************************/
void cForecastIO::Action(void) {
    loopActive = true;
    ReadForecastInitial();
    waitMutex.Lock();
    while (loopActive && Running()) {
        waitCondition.TimedWait(waitMutex, 1000 * 60);
        if (!loopActive)
            break;
        const cWeatherforecastConfig config = ReadWeatherConfig();
        if (config.changed || !CacheFileValid(config.updateInterval))
            ReadForecast();
    }
    waitMutex.Unlock();
}

void cForecastIO::Stop() {
    loopActive = false;
    waitCondition.Broadcast();
    Cancel(1);
    while (Active())
        cCondWait::SleepMs(10);
}

bool cForecastIO::ForecastMatchesLocation(void) {
    cMutexLock lock(&weatherConfigMutex);
    return ForecastMatchesLocationLocked();
}

bool cForecastIO::ForecastMatchesLocationLocked(void) {
    return hasForecastLocation && forecastLat == weatherConfig.lat && forecastLon == weatherConfig.lon;
}

cForecast *cForecastIO::GetCurrentForecast(void) {
    cMutexLock lock(&weatherConfigMutex);
    return GetCurrentForecastLocked();
}

cForecast *cForecastIO::GetCurrentForecastLocked(void) {
    if (!ForecastMatchesLocationLocked())
        return NULL;
    time_t now = time(0);
    if (current && current->TimeMatch(now)) {
        return current;
    }
    if (hourly) {
        return hourly->GetCurrent();
    }
    return NULL;
}

bool cForecastIO::SetCurrentWeather(cServiceCurrentWeather *call) {
    cMutexLock settings(&weatherConfigMutex);
    cForecast *currentForecast = GetCurrentForecastLocked();
    if (!currentForecast)
        return false;

    call->timeStamp = currentForecast->GetDateTimeString();
    call->temperature = currentForecast->GetTemperatureString();
    call->apparentTemperature = currentForecast->GetApparentTemperatureString();
    call->summary = currentForecast->GetSummary();
    call->icon = currentForecast->GetIcon();
    call->precipitationIntensity = currentForecast->GetPrecipIntensityString();
    call->precipitationProbability = currentForecast->GetPrecipProbabilityPercent();
    call->precipitationType = currentForecast->GetPercipType();
    call->humidity = currentForecast->GetHumidityPercent();
    call->windSpeed = currentForecast->GetWindSpeedString();
    call->windBearing = currentForecast->GetWindBearing();
    call->windBearingString = currentForecast->GetWindBearingString();
    call->visibility = currentForecast->GetVisibilityString();
    call->cloudCover = currentForecast->GetCloudCoverPercent();
    call->pressure = currentForecast->GetPressureString();
    call->ozone = currentForecast->GetOzoneString();

    cForecast *dailyForecast = daily ? daily->GetFirstDaily() : NULL;
    if (!dailyForecast)
        return true;

    call->minTemperature = dailyForecast->GetTemperatureMinString();
    call->maxTemperature = dailyForecast->GetTemperatureMaxString();

    return true;
}

// Copy native values, not the localized display strings used by the legacy service.
static cServiceWeatherPointV1 CopyWeatherPoint(cForecast *forecast) {
    cServiceWeatherPointV1 point;
    point.timeStamp = forecast->GetTime();
    point.temperature = forecast->GetTemperature();
    point.apparentTemperature = forecast->GetApparentTemperature();
    point.minTemperature = forecast->GetTemperatureMin();
    point.maxTemperature = forecast->GetTemperatureMax();
    point.summary = forecast->GetSummary();
    point.icon = forecast->GetIcon();
    point.precipitationAmount = forecast->GetPrecipIntensity();
    point.precipitationProbability = forecast->GetPrecipProbability();
    point.precipitationType = forecast->GetPercipType();
    point.humidity = forecast->GetHumidity();
    point.windSpeed = forecast->GetWindSpeed();
    point.windBearing = forecast->GetWindBearing();
    point.visibility = forecast->GetVisibility();
    point.cloudCover = forecast->GetCloudCover();
    point.pressure = forecast->GetPressure();
    point.sunrise = forecast->GetSunrise();
    point.sunset = forecast->GetSunset();
    return point;
}

void cForecastIO::SetWeatherForecast(cServiceWeatherForecastV1 *call) {
    cServiceWeatherForecastV1 snapshot;
    cMutexLock settings(&weatherConfigMutex);
    if (!ForecastMatchesLocationLocked()) {
        *call = std::move(snapshot);
        return;
    }
    cForecast *forecast = GetCurrentForecastLocked();
    if (forecast) {
        snapshot.hasCurrent = true;
        snapshot.currentIsForecast = forecast != current;
        snapshot.current = CopyWeatherPoint(forecast);
    }
    if (hourly) {
        for (cForecast *step = hourly->GetFirstHourly(); step; step = hourly->GetNext())
            snapshot.hourly.push_back(CopyWeatherPoint(step));
    }
    if (daily) {
        for (cForecast *day = daily->GetFirstDaily(); day; day = daily->GetNext())
            snapshot.daily.push_back(CopyWeatherPoint(day));
    }
    *call = std::move(snapshot);
}

/*****************************************************************
* PRIVATE FUNCTIONS
*****************************************************************/

void cForecastIO::Clear(void) {
    if (current) {
        delete current;
        current = NULL;
    }
    if (hourly) {
        delete hourly;
        hourly = NULL;
    }
    if (daily) {
        delete daily;
        daily = NULL;
    }
}

bool cForecastIO::CacheFileValid(int interval) {
    if (!FileExists(forecastFile)) {
        dsyslog("weatherforecast: no cached forecast available");
        return false;
    }
    if (interval < 10)
        interval = 10;
    int cacheDuration = interval * 60;
    time_t fileCreation = FileCreationTime(forecastFile);
    time_t now = time(0);
    int age = now - fileCreation;
    if (age > cacheDuration) {
        dsyslog("weatherforecast: cached forecast is outdated (age %dh %dmin, cache duration %dmin)", age / 3600, (age % 3600) / 60, interval);
        return false;
    }
    return true;
}

static bool ValidForecastRoot(json_t *root) {
    json_t *list = json_object_get(json_object_get(root, "forecast"), "list");
    return json_is_object(json_object_get(root, "weather")) &&
        json_is_array(list) && json_array_size(list) > 0;
}

// Old cache files already contain the coordinates returned by OpenWeatherMap.
// New requests are rounded to four decimals; allow only that rounding error.
static bool CacheMatchesLocation(const string &json, const cWeatherforecastConfig &config) {
    json_t *root = json_loads(json.c_str(), 0, NULL);
    json_t *coord = json_object_get(json_object_get(root, "weather"), "coord");
    json_t *lat = json_object_get(coord, "lat");
    json_t *lon = json_object_get(coord, "lon");
    bool matches = ValidForecastRoot(root) && json_is_number(lat) && json_is_number(lon) &&
        std::fabs(json_number_value(lat) - config.lat) <= 0.00015 &&
        std::fabs(json_number_value(lon) - config.lon) <= 0.00015;
    json_decref(root);
    return matches;
}

bool cForecastIO::PublishForecast(const cWeatherforecastConfig &config, string &json, bool fetched) {
    json_t *root = json_loads(json.c_str(), 0, NULL);
    bool valid = ValidForecastRoot(root);
    json_decref(root);
    if (!valid)
        return false;
    // Reject obsolete responses without holding either lock during HTTP.
    // Lock order: forecasts, then configuration (also used by the readers).
    {
        cThreadLock forecasts(this);
        cMutexLock settings(&weatherConfigMutex);
        if (!SameWeatherSource(config, weatherConfig))
            return false;
        Clear();
        hasForecastLocation = ParseForecast(json);
        if (!hasForecastLocation)
            return false;
        forecastLat = config.lat;
        forecastLon = config.lon;
        if (fetched)
            weatherConfig.changed = false;
    }
    // A concurrent location change makes this cache unusable on the next start;
    // the in-memory service also checks the configured coordinates.
    if (fetched)
        WriteIntoFile(forecastFile, json);
    return true;
}

void cForecastIO::ReadForecastInitial(void) {
    const cWeatherforecastConfig config = ReadWeatherConfig();
    string cached = FileExists(forecastFile) ? ReadFromFile(forecastFile) : "";
    bool matching = CacheMatchesLocation(cached, config);
    if (!matching || !CacheFileValid(config.updateInterval)) {
        dsyslog("weatherforecast: fetching forecast newly from openweathermap");
        string forecastJson = FetchOnlineForecast(config);
        if (PublishForecast(config, forecastJson, true))
            return;
        cMutexLock lock(&weatherConfigMutex);
        if (SameWeatherSource(config, weatherConfig))
            weatherConfig.changed = true;
    }
    if (matching) {
        dsyslog("weatherforecast: using cached forecast");
        PublishForecast(config, cached, false);
    }
}

void cForecastIO::ReadForecast(void) {
    const cWeatherforecastConfig config = ReadWeatherConfig();
    dsyslog("weatherforecast: updating forecast from openweathermap");
    string forecastJson = FetchOnlineForecast(config);
    PublishForecast(config, forecastJson, true);
}

// request one endpoint, returns the JSON or "" on error

string cForecastIO::FetchUrl(const string &endpoint, const cWeatherforecastConfig &config) {
    stringstream url;
    url.imbue(locale::classic());
    url << fixed << setprecision(4);
    url << baseURL << "/" << endpoint;
    url << "?lat=" << config.lat << "&lon=" << config.lon;
    url << "&units=metric&lang=" << language;
    dsyslog("weatherforecast: calling URL %s&appid=...", url.str().c_str());
    url << "&appid=" << config.userApiKey;

    string output;
    if (!CurlGetUrl(url.str().c_str(), &output) || output.empty()) {
        esyslog("weatherforecast: requesting '%s' from openweathermap failed", endpoint.c_str());
        return "";
    }

    // on error OWM answers e.g. {"cod":401, "message": "Invalid API key. ..."}

    json_error_t error;
    json_t *root = json_loads(output.c_str(), 0, &error);
    if (!json_is_object(root)) {
        esyslog("weatherforecast: got invalid JSON for '%s' from openweathermap", endpoint.c_str());
        json_decref(root);
        return "";
    }
    json_t *cod = json_object_get(root, "cod");
    int code = json_is_integer(cod) ? json_integer_value(cod) : json_is_string(cod) ? atoi(json_string_value(cod)) : 200;
    if (code != 200) {
        // Do not log provider-supplied error text; it could reflect credentials.
        esyslog("weatherforecast: openweathermap '%s' failed with %d", endpoint.c_str(), code);
        json_decref(root);
        return "";
    }
    json_decref(root);
    return output;
}

string cForecastIO::FetchOnlineForecast(const cWeatherforecastConfig &config) {
    if (config.userApiKey.empty()) {
        esyslog("weatherforecast: no OpenWeatherMap API key configured, see plugin setup");
        return "";
    }
    if (config.lat == 0.0 && config.lon == 0.0) {
        esyslog("weatherforecast: no location configured, see plugin setup");
        return "";
    }
    string weather = FetchUrl("weather", config);
    if (weather.empty())
        return "";
    string forecast = FetchUrl("forecast", config);
    if (forecast.empty())
        return "";
    return "{\"weather\":" + weather + ",\"forecast\":" + forecast + "}";
}

bool cForecastIO::ParseForecast(string &jsonForecast) {
    if (jsonForecast.empty())
        return false;

    json_error_t error;
    json_t *root = json_loads(jsonForecast.c_str(), 0, &error);
    if (!json_is_object(root)) {
        esyslog("weatherforecast: cached forecast is invalid");
        json_decref(root);
        return false;
    }

    //current weather
    json_t *currentWeather = json_object_get(root, "weather");
    if (json_is_object(currentWeather)) {
        current = new cForecast();
        current->SetForecastType(ftCurrent);
        current->SetOwmForecast(currentWeather, currentPeriod);
    }

    //3 hour steps
    json_t *list = json_object_get(json_object_get(root, "forecast"), "list");
    if (!json_is_array(list)) {
        json_decref(root);
        return false;
    }
    hourly = new cForecasts();
    hourly->SetForecastType(ftHourly);
    hourly->SetMaxHourly(48 * 3600 / stepPeriod);
    size_t index;
    json_t *jStep;
    json_array_foreach(list, index, jStep) {
        cForecast *step = new cForecast();
        step->SetOwmForecast(jStep, stepPeriod);
        hourly->Add(step);
    }

    //the current weather has no probability of precipitation, take it from its step
    if (current) {
        for (auto step : hourly->GetDataPoints()) {
            if (step->NotPast(current->GetTime())) {
                current->SetPrecipProbability(step->GetPrecipProbability());
                break;
            }
        }
    }

    //days, summarized from the steps of each (local) day, late in the evening
    //today may have no step left, then today is the current weather only
    auto dayStart = [](time_t t) {
        struct tm tm;
        localtime_r(&t, &tm);
        tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
        tm.tm_isdst = -1;
        return mktime(&tm);
    };
    map<time_t, vector<cForecast*>> days;
    for (auto step : hourly->GetDataPoints())
        days[dayStart(step->GetTime())].push_back(step);
    time_t today = current ? dayStart(current->GetTime()) : 0;
    if (current && days.find(today) == days.end())
        days[today].push_back(current);

    daily = new cForecasts();
    daily->SetForecastType(ftDaily);
    for (auto &day : days) {
        if (day.first < today)
            continue;
        cForecast *dayForecast = new cForecast();
        dayForecast->SetOwmDaily(day.first, day.second, day.first == today ? current : NULL);
        daily->Add(dayForecast);
    }

    json_decref(root);
    return true;
}
