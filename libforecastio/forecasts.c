#include <vdr/plugin.h>
#include <string>
#include "forecasts.h"

using namespace std;

cForecasts::cForecasts(void) {
    type = ftUnknownForecast;
    summary = "";
    icon = "";
    dataPointPointer = 0;
    dataPointEnd = 0;
    maxHourly = 0;
}

cForecasts::~cForecasts() {
    for (auto dataPoint : dataPoints)
        delete dataPoint;
}

void cForecasts::Add(cForecast *forecast) {
    forecast->SetForecastType(type);
    if (dataPoints.empty()) {
        summary = forecast->GetSummary();
        icon = forecast->GetIcon();
    }
    dataPoints.push_back(forecast);
}

int cForecasts::NumHourly(void) {
    int num = 0;
    cForecast *f = GetFirstHourly();
    while (f) {
        num++;
        f = GetNext();
    }
    return num;
}

int cForecasts::NumDaily(void) {
    int num = 0;
    cForecast *f = GetFirstDaily();
    while (f) {
        num++;
        f = GetNext();
    }
    return num;
}

cForecast *cForecasts::GetForecast(int dataPoint) {
    if (dataPoint < 0 || dataPoint >= (int)dataPoints.size())
        return NULL;
    return dataPoints[dataPoint];
}

cForecast *cForecasts::GetCurrent(void) {
    time_t now = time(0);
    for (auto dataPoint : dataPoints) {
        if (dataPoint->NotPast(now))
            return dataPoint;
    }
    return NULL;
}

cForecast *cForecasts::GetFirstHourly(void) {
    time_t now = time(0);
    for (int i = 0; i < (int)dataPoints.size(); i++) {
        if (dataPoints[i]->NotPast(now)) {
            dataPointPointer = i;
            dataPointEnd = dataPoints.size();
            if (maxHourly > 0 && i + maxHourly < dataPointEnd)
                dataPointEnd = i + maxHourly;
            return dataPoints[dataPointPointer];
        }
    }
    return NULL;
}

cForecast *cForecasts::GetFirstDaily(void) {
    time_t now = time(0);
    for (int i = 0; i < (int)dataPoints.size(); i++) {
        if (dataPoints[i]->DayMatch(now)) {
            dataPointPointer = i;
            dataPointEnd = dataPoints.size();
            return dataPoints[dataPointPointer];
        }
    }
    return NULL;
}

cForecast *cForecasts::GetNext(void) {
    dataPointPointer++;
    if (dataPointPointer < dataPointEnd && dataPointPointer < (int)dataPoints.size()) {
        return dataPoints[dataPointPointer];
    }
    dataPointPointer = 0;
    return NULL;
}

void cForecasts::Debug(void) {
    if (type == ftHourly) {
        dsyslog("weatherforecast: 3 hour steps forecast");
    } else if (type == ftDaily) {
        dsyslog("weatherforecast: daily forecast");
    } 
    dsyslog("weatherforecast: summary: \"%s\"", summary.c_str());
    dsyslog("weatherforecast: icon: \"%s\"", icon.c_str());
    for (int i = 0; i < (int)dataPoints.size(); i++) {
        dsyslog("weatherforecast: ------------ %s %d -----------", (type == ftHourly)?"Hour":"Day", i);
        dataPoints[i]->Debug();
    }
}
