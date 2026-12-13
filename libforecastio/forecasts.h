#ifndef __FORECASTS_H
#define __FORECASTS_H

#include <string>
#include <vector>
#include "forecast.h"

using namespace std;

class cForecasts {
private:
    eForecastType type;
    string summary;
    string icon;
    vector<cForecast*> dataPoints;
    int dataPointPointer;
    int dataPointEnd;
    int maxHourly;
public:
    cForecasts(void);
    virtual ~cForecasts(void);
    void Add(cForecast *forecast);
    void SetForecastType(eForecastType type) { this->type = type; };
    void SetMaxHourly(int max) { maxHourly = max; };
    string GetSummary(void) { return summary; };
    string GetIcon(void) { return icon; };
    const vector<cForecast*> &GetDataPoints(void) { return dataPoints; };
    int NumHourly(void);
    int NumDaily(void);
    cForecast *GetForecast(int dataPoint);
    cForecast *GetCurrent(void);
    cForecast *GetFirstHourly(void);
    cForecast *GetFirstDaily(void);
    cForecast *GetNext(void);
    void Debug(void);
};


#endif //__FORECASTS_H
