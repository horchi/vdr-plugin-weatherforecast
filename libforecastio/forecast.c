#include <vdr/plugin.h>
#include <string>
#include <sstream>
#include <cstdlib>
#include <jansson.h>
#include "forecast.h"

using namespace std;

cForecast::cForecast(void) {
    type = ftUnknownForecast;
    forecastTime = 0;
    period = 3600;
    summary = "";
    icon = "";
    sunriseTime = 0;
    sunsetTime = 0;
    moonPhase = 0.0;
    precipIntensity = 0.0;
    precipProbability = 0.0;
    percipType = "";
    temperature = 0.0;
    apparentTemperature = 0.0;
    temperatureMin = 0.0;
    temperatureMinTime = 0;
    temperatureMax = 0.0;
    temperatureMaxTime = 0;
    humidity = 0.0;
    windSpeed = 0.0;
    windBearing = 0;
    visibility = 0.0;
    cloudCover = 0.0;
    pressure = 0.0;
    ozone = 0.0;
}

cForecast::~cForecast() {
}

//***************************************************************************
// OpenWeatherMap helpers
//***************************************************************************

static json_t *JsonPath(json_t *jNode, const char *path) {
    // 'main/temp' or 'weather[0]/icon'
    string sPath = path;
    size_t pos = 0;
    while (jNode && pos <= sPath.size()) {
        size_t next = sPath.find('/', pos);
        string part = sPath.substr(pos, next == string::npos ? string::npos : next - pos);
        int index = -1;
        size_t bracket = part.find('[');
        if (bracket != string::npos) {
            index = atoi(part.c_str() + bracket + 1);
            part = part.substr(0, bracket);
        }
        jNode = json_object_get(jNode, part.c_str());
        if (index >= 0)
            jNode = json_is_array(jNode) ? json_array_get(jNode, index) : NULL;
        if (next == string::npos)
            break;
        pos = next + 1;
    }
    return jNode;
}

static double OwmFloat(json_t *jNode, const char *path, double def = 0.0) {
    json_t *jValue = JsonPath(jNode, path);
    if (json_is_number(jValue))
        return json_number_value(jValue);
    return def;
}

static string OwmString(json_t *jNode, const char *path) {
    json_t *jValue = JsonPath(jNode, path);
    if (json_is_string(jValue))
        return json_string_value(jValue);
    return "";
}

// OWM descriptions are lowercase ('leichter Regen', 'überwiegend bewölkt')

static string Capitalize(string text) {
    if (text.empty())
        return text;
    unsigned char c = text[0];
    if (c >= 'a' && c <= 'z') {
        text[0] = c - 'a' + 'A';
    } else if (c == 0xC3 && text.size() > 1) {
        unsigned char c2 = text[1];
        if (c2 == 0xA4 || c2 == 0xB6 || c2 == 0xBC)   // ä ö ü
            text[1] = c2 - 0x20;
    }
    return text;
}

// map the OWM condition (https://openweathermap.org/weather-conditions) to the
//  icon names of forecast.io which are used by the skins

static string OwmIcon(int id, const string &owmIcon) {
    bool night = owmIcon.size() > 2 && owmIcon[2] == 'n';
    if (id == 511 || (id >= 611 && id <= 616))
        return "sleet";
    if (id >= 200 && id < 600)
        return "rain";
    if (id >= 600 && id < 700)
        return "snow";
    if (id == 771 || id == 781)
        return "wind";
    if (id >= 700 && id < 800)
        return "fog";
    if (id == 800)
        return night ? "clear-night" : "clear-day";
    if (id == 801 || id == 802)
        return night ? "partly-cloudy-night" : "partly-cloudy-day";
    return "cloudy";
}

//***************************************************************************
// Set OWM Forecast
//   one item of 'list' of /data/2.5/forecast (period 3h) or the response
//   of /data/2.5/weather (current), requested with 'units=metric'
//***************************************************************************

void cForecast::SetOwmForecast(json_t *owm, int period) {
    this->period = period;
    forecastTime = (time_t)OwmFloat(owm, "dt");
    summary = Capitalize(OwmString(owm, "weather[0]/description"));
    icon = OwmIcon((int)OwmFloat(owm, "weather[0]/id", 804), OwmString(owm, "weather[0]/icon"));
    sunriseTime = (time_t)OwmFloat(owm, "sys/sunrise");
    sunsetTime = (time_t)OwmFloat(owm, "sys/sunset");
    precipProbability = OwmFloat(owm, "pop");
    // amount of the period [mm] (current: last hour)
    const char *rainPath = period > 3600 ? "rain/3h" : "rain/1h";
    const char *snowPath = period > 3600 ? "snow/3h" : "snow/1h";
    float rain = OwmFloat(owm, rainPath);
    float snow = OwmFloat(owm, snowPath);
    precipIntensity = rain + snow;
    percipType = snow > rain ? "snow" : (rain > 0.0 ? "rain" : "");
    temperature = OwmFloat(owm, "main/temp");
    apparentTemperature = OwmFloat(owm, "main/feels_like");
    temperatureMin = OwmFloat(owm, "main/temp_min", temperature);
    temperatureMinTime = forecastTime;
    temperatureMax = OwmFloat(owm, "main/temp_max", temperature);
    temperatureMaxTime = forecastTime;
    humidity = OwmFloat(owm, "main/humidity") / 100.0;
    windSpeed = OwmFloat(owm, "wind/speed") * 3.6;              // m/s -> km/h
    windBearing = (int)OwmFloat(owm, "wind/deg");
    visibility = OwmFloat(owm, "visibility") / 1000.0;          // m -> km
    cloudCover = OwmFloat(owm, "clouds/all") / 100.0;
    pressure = OwmFloat(owm, "main/pressure");
    ozone = 0.0;
    moonPhase = 0.0;
}

//***************************************************************************
// Set OWM Daily
//   summary of the 3h steps of one day, the current weather completes
//   min / max of today
//***************************************************************************

void cForecast::SetOwmDaily(time_t dayStart, const vector<cForecast*> &steps, cForecast *current) {
    period = 86400;
    forecastTime = dayStart;
    if (steps.empty())
        return;

    // summary, icon and wind bearing of the step next to noon

    cForecast *noon = steps[0];
    for (auto step : steps) {
        if (labs(step->forecastTime - (dayStart + 12*3600)) < labs(noon->forecastTime - (dayStart + 12*3600)))
            noon = step;
    }
    summary = noon->summary;
    icon = noon->icon;
    size_t night = icon.find("-night");
    if (night != string::npos)
        icon.replace(night, 6, "-day");
    windBearing = noon->windBearing;

    float rain = 0.0, snow = 0.0;
    temperatureMin = steps[0]->temperature;
    temperatureMinTime = steps[0]->forecastTime;
    temperatureMax = steps[0]->temperature;
    temperatureMaxTime = steps[0]->forecastTime;

    for (auto step : steps) {
        if (step->temperature < temperatureMin) {
            temperatureMin = step->temperature;
            temperatureMinTime = step->forecastTime;
        }
        if (step->temperature > temperatureMax) {
            temperatureMax = step->temperature;
            temperatureMaxTime = step->forecastTime;
        }
        if (step->precipProbability > precipProbability)
            precipProbability = step->precipProbability;
        if (step->percipType == "snow")
            snow += step->precipIntensity;
        else
            rain += step->precipIntensity;
        if (step->windSpeed > windSpeed)
            windSpeed = step->windSpeed;
        temperature += step->temperature;
        apparentTemperature += step->apparentTemperature;
        humidity += step->humidity;
        visibility += step->visibility;
        cloudCover += step->cloudCover;
        pressure += step->pressure;
    }

    int count = steps.size();
    temperature /= count;
    apparentTemperature /= count;
    humidity /= count;
    visibility /= count;
    cloudCover /= count;
    pressure /= count;
    precipIntensity = rain + snow;                              // amount of the day [mm]
    percipType = snow > rain ? "snow" : (rain > 0.0 ? "rain" : "");

    if (current) {
        if (current->temperature < temperatureMin) {
            temperatureMin = current->temperature;
            temperatureMinTime = current->forecastTime;
        }
        if (current->temperature > temperatureMax) {
            temperatureMax = current->temperature;
            temperatureMaxTime = current->forecastTime;
        }
        sunriseTime = current->sunriseTime;
        sunsetTime = current->sunsetTime;
    }
}

bool cForecast::TimeMatch(time_t compare) {
    //forecast is valid if compare time is within its period
    int difference = abs(compare - forecastTime);
    if (difference <= period / 2)
        return true;
    return false;
}

bool cForecast::NotPast(time_t compare) {
    //forecast is not over and starts within one period
    return forecastTime + period / 2 > compare && forecastTime - compare < period;
}

bool cForecast::DayMatch(time_t compare) {
    int difference = compare - forecastTime;
    if (difference >= 0 && difference < 86400)
        return true;
    return false;
}

string cForecast::GetDate(time_t myTime) {
    struct tm *ts;
    ts = localtime(&myTime);
    return *cString::sprintf("%d.%02d", ts->tm_mday, ts->tm_mon+1);
}

string cForecast::GetTime(time_t myTime) {
    struct tm *ts;
    ts = localtime(&myTime);
    return *cString::sprintf("%02d:%02d", ts->tm_hour, ts->tm_min);
}

string cForecast::GetDateTime(time_t myTime) {
    struct tm *ts;
    ts = localtime(&myTime);
    return *cString::sprintf("%d.%02d %02d:%02d", ts->tm_mday, ts->tm_mon+1, ts->tm_hour, ts->tm_min);
}

string cForecast::GetWindBearingString(void) {
    string sBearing = "";
    if (windBearing >= 349 || windBearing <= 11) {
        sBearing = "N";
    } else if (windBearing > 11 && windBearing <= 34) {
        sBearing = "NNE";
    } else if (windBearing > 34 && windBearing <= 56) {
        sBearing = "NE";
    } else if (windBearing > 56 && windBearing <= 79) {
        sBearing = "ENE";
    } else if (windBearing > 79 && windBearing <= 101) {
        sBearing = "E";
    } else if (windBearing > 101 && windBearing <= 123) {
        sBearing = "ESE";
    } else if (windBearing > 123 && windBearing <= 145) {
        sBearing = "SE";
    } else if (windBearing > 145 && windBearing <= 168) {
        sBearing = "SSE";
    } else if (windBearing > 168 && windBearing <= 191) {
        sBearing = "S";
    } else if (windBearing > 191 && windBearing <= 213) {
        sBearing = "SSW";
    } else if (windBearing > 213 && windBearing <= 235) {
        sBearing = "SW";
    } else if (windBearing > 235 && windBearing <= 258) {
        sBearing = "WSW";
    } else if (windBearing > 258 && windBearing <= 281) {
        sBearing = "W";
    } else if (windBearing > 281 && windBearing <= 303) {
        sBearing = "WNW";
    } else if (windBearing > 303 && windBearing <= 325) {
        sBearing = "NW";
    } else if (windBearing > 325 && windBearing <= 348) {
        sBearing = "NNW";
    }
    return sBearing;
}

void cForecast::Debug(bool verbose) {
    if (type == ftCurrent) {
        dsyslog("weatherforecast: current weather for %s at %s, summary: \"%s\", icon: \"%s\"", GetDate(forecastTime).c_str(), GetTime(forecastTime).c_str(), summary.c_str(), icon.c_str());
    } else if (type == ftHourly) {
        dsyslog("weatherforecast: hourly weather for %s on %s, summary: \"%s\", icon: \"%s\"", GetDate(forecastTime).c_str(), GetTime(forecastTime).c_str(), summary.c_str(), icon.c_str());
    } else if (type == ftDaily) {
        dsyslog("weatherforecast: daily weather for %s, summary: \"%s\", icon: \"%s\"", GetDate(forecastTime).c_str(), summary.c_str(), icon.c_str());
    }

    if (!verbose)
        return;
    dsyslog("weatherforecast: sunrise time %ld, sunset time: %ld, moon phase %f", sunriseTime, sunsetTime, moonPhase);
    dsyslog("weatherforecast: min temp %f at %ld, max temp %f at %ld", temperatureMin, temperatureMinTime, temperatureMax, temperatureMaxTime);
    dsyslog("weatherforecast: precipInt %f, precipProp: %f, type %s", precipIntensity, precipProbability, percipType.c_str());
    dsyslog("weatherforecast: temperature %f °C, apparentTemp %f °C, humidity: %f", temperature, apparentTemperature, humidity);
    dsyslog("weatherforecast: windSpeed %f, windBearing: %d, visibility %f, cloudCover: %f, pressure %f, ozone: %f", windSpeed, windBearing, visibility, cloudCover, pressure, ozone);
}
