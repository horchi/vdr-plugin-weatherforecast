/*
 * weatherforecast.c: A plugin for the Video Disk Recorder
 *
 * See the README file for copyright information and how to reach the author.
 *
 * $Id$
 */

#include <vdr/plugin.h>
#include <libskindesignerapi/skindesignerapi.h>
#include "config.h"
#include "setup.h"
#include "libforecastio/forecastio.h"
#include "libforecastio/locator.h"
#include "weatherosd.h"
#include "services.h"
#include "HISTORY.h"
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

//***************************************************************************
// Constants
//***************************************************************************
static const char *DESCRIPTION    = "Weatherforecast based on OpenWeatherMap";

//***************************************************************************
// Globals
//***************************************************************************
cWeatherforecastConfig weatherConfig;

//***************************************************************************
// cPluginWeatherforecast
//***************************************************************************
class cPluginWeatherforecast : public cPlugin {
private:
    skindesignerapi::cPluginStructure *plugStruct;
    cForecastIO *forecastIO;
public:
    cPluginWeatherforecast(void);
    virtual ~cPluginWeatherforecast();
    virtual const char *Version(void) { return VERSION; }
    virtual const char *Description(void) { return DESCRIPTION; }
    virtual const char *CommandLineHelp(void);
    virtual bool ProcessArgs(int argc, char *argv[]);
    virtual bool Initialize(void);
    virtual bool Start(void);
    virtual void Stop(void);
    virtual void Housekeeping(void);
    virtual void MainThreadHook(void);
    virtual cString Active(void);
    virtual time_t WakeupTime(void);
    virtual const char *MainMenuEntry(void) { return tr("WeatherForecast"); }
    virtual cOsdObject *MainMenuAction(void);
    virtual cMenuSetupPage *SetupMenu(void);
    virtual bool SetupParse(const char *Name, const char *Value);
    virtual bool Service(const char *Id, void *Data = NULL);
    virtual const char **SVDRPHelpPages(void);
    virtual cString SVDRPCommand(const char *Command, const char *Option, int &ReplyCode);
};

cPluginWeatherforecast::cPluginWeatherforecast(void) {
    plugStruct = NULL;
    forecastIO = NULL;
}

cPluginWeatherforecast::~cPluginWeatherforecast() {
    delete forecastIO;
    delete plugStruct;
}

const char *cPluginWeatherforecast::CommandLineHelp(void) {
    return NULL;
}

bool cPluginWeatherforecast::ProcessArgs(int argc, char *argv[]) {
    return true;
}

bool cPluginWeatherforecast::Initialize(void) {
    //check geolocation on first start
    if (weatherConfig.city.size() == 0) {
        dsyslog("weatherforecast: location not set, setting from own public IP");
        cForecastLocator locator;
        if (locator.ReadLocationByIP()) {
            locator.WriteToSetup(this);
        }
        dsyslog("weatherforecast: location wrote to setup");
    }
    return true;
}

bool cPluginWeatherforecast::Start(void) {
    string cacheDir = cPlugin::CacheDirectory(PLUGIN_NAME_I18N);
    forecastIO = new cForecastIO(cacheDir);
    forecastIO->Start();
    
    plugStruct = new skindesignerapi::cPluginStructure();
    plugStruct->name = "weatherforecast";
    plugStruct->libskindesignerAPIVersion = LIBSKINDESIGNERAPIVERSION;

    skindesignerapi::cTokenContainer *tkMenuRoot = new skindesignerapi::cTokenContainer();
    cWeatherOsd::DefineTokens(eMenus::root, tkMenuRoot);
    plugStruct->RegisterMenu((int)eMenus::root, skindesignerapi::mtList, "weatherforecast.xml", tkMenuRoot);

    skindesignerapi::cTokenContainer *tkDetailCurrent = new skindesignerapi::cTokenContainer();
    cWeatherOsd::DefineTokens(eMenus::detailCurrent, tkDetailCurrent);
    plugStruct->RegisterMenu((int)eMenus::detailCurrent, skindesignerapi::mtText, "weatherforecastdetailcurrent.xml", tkDetailCurrent);

    skindesignerapi::cTokenContainer *tkDetailHourly = new skindesignerapi::cTokenContainer();
    cWeatherOsd::DefineTokens(eMenus::detailHourly, tkDetailHourly);
    plugStruct->RegisterMenu((int)eMenus::detailHourly, skindesignerapi::mtText, "weatherforecastdetailhourly.xml", tkDetailHourly);

    skindesignerapi::cTokenContainer *tkDetailDaily = new skindesignerapi::cTokenContainer();
    cWeatherOsd::DefineTokens(eMenus::detailDaily, tkDetailDaily);
    plugStruct->RegisterMenu((int)eMenus::detailDaily, skindesignerapi::mtText, "weatherforecastdetaildaily.xml", tkDetailDaily);

    if (!skindesignerapi::SkindesignerAPI::RegisterPlugin(plugStruct)) {
        esyslog("weatherforecast: skindesigner not available");
    } else {
        dsyslog("weatherforecast: successfully registered at skindesigner, id %d", plugStruct->id);
    }
    return true;
}

void cPluginWeatherforecast::Stop(void) {
    if (forecastIO) {
        forecastIO->Stop();
    }
}

void cPluginWeatherforecast::Housekeeping(void) {

}

void cPluginWeatherforecast::MainThreadHook(void) {

}

cString cPluginWeatherforecast::Active(void) {
    return NULL;
}

time_t cPluginWeatherforecast::WakeupTime(void) {
    return 0;
}

cOsdObject *cPluginWeatherforecast::MainMenuAction(void) {
    cWeatherOsd *menu = new cWeatherOsd(forecastIO, plugStruct);
    return menu;
}

cMenuSetupPage *cPluginWeatherforecast::SetupMenu(void) {
    return new cWeatherforecastSetup();
}

bool cPluginWeatherforecast::SetupParse(const char *Name, const char *Value) {
    return weatherConfig.SetupParse(Name, Value);
}

static cServiceWeatherConfigV1 PublicWeatherConfig(const cWeatherforecastConfig &config) {
    cServiceWeatherConfigV1 result;
    result.city = config.city;
    result.latitude = config.lat;
    result.longitude = config.lon;
    result.updateInterval = config.updateInterval;
    result.apiKeyConfigured = !config.userApiKey.empty();
    result.refreshPending = config.changed;
    return result;
}

static string ConfigCoordinate(float value) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << value;
    return stream.str();
}

static bool ValidCity(const string &city) {
    return city.size() <= 99 && city.find_first_of("\r\n") == string::npos &&
        city.find('\0') == string::npos;
}

static bool ValidApiKey(const string &key) {
    // The existing setup field holds up to 99 bytes. OpenWeatherMap keys are
    // alphanumeric; don't permit query delimiters or setup-file control bytes.
    return !key.empty() && key.size() <= 99 &&
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == string::npos;
}

bool cPluginWeatherforecast::Service(const char *Id, void *Data) {
    if (strcmp(Id, "Weatherforecast-GetConfig-v1.0") == 0) {
        if (Data)
            *static_cast<cServiceWeatherConfigV1 *>(Data) = PublicWeatherConfig(ReadWeatherConfig());
        return true;
    }
    if (strcmp(Id, "Weatherforecast-SetConfig-v1.0") == 0) {
        if (!Data)
            return true;
        cServiceWeatherConfigUpdateV1 *call = static_cast<cServiceWeatherConfigUpdateV1 *>(Data);
        const cWeatherforecastConfig previous = ReadWeatherConfig();
        call->config = PublicWeatherConfig(previous);
        if (!cThread::IsMainThread()) {
            call->result = eWeatherConfigResultV1::wrongThread;
            return true;
        }
        if ((call->setLocation && (!ValidCity(call->city) ||
                !std::isfinite(call->latitude) || !std::isfinite(call->longitude) ||
                call->latitude < -90 || call->latitude > 90 ||
                call->longitude < -180 || call->longitude > 180)) ||
            (call->setInterval && (call->updateInterval < 10 || call->updateInterval > 1440)) ||
            (call->replaceApiKey && !ValidApiKey(call->apiKey))) {
            call->result = eWeatherConfigResultV1::invalidInput;
            return true;
        }
        cWeatherforecastConfig next = previous;
        if (call->setLocation) {
            next.city = call->city;
            next.lat = call->latitude;
            next.lon = call->longitude;
        }
        if (call->setInterval)
            next.updateInterval = call->updateInterval;
        if (call->replaceApiKey)
            next.userApiKey = call->apiKey;
        const auto store = [this, call](const cWeatherforecastConfig &config) {
            if (call->setLocation) {
                SetupStore("city", config.city.c_str());
                SetupStore("lat", ConfigCoordinate(config.lat).c_str());
                SetupStore("lon", ConfigCoordinate(config.lon).c_str());
            }
            if (call->setInterval)
                SetupStore("updateinterval", config.updateInterval);
            if (call->replaceApiKey)
                SetupStore("userapikey", config.userApiKey.c_str());
        };
        if (next.city != previous.city || next.updateInterval != previous.updateInterval ||
            !SameWeatherSource(next, previous)) {
            store(next);
            if (!Setup.Save()) {
                store(previous);
                call->result = eWeatherConfigResultV1::saveFailed;
                return true;
            }
            ApplyWeatherConfig(next);
        }
        call->config = PublicWeatherConfig(ReadWeatherConfig());
        call->result = eWeatherConfigResultV1::applied;
        return true;
    }
    if (strcmp(Id, "Weatherforecast-GetForecast-v1.0") == 0) {
        if (!Data)
            return true; // service discovery
        cServiceWeatherForecastV1 *call = static_cast<cServiceWeatherForecastV1 *>(Data);
        if (!forecastIO) {
            *call = cServiceWeatherForecastV1();
            return true;
        }
        cThreadLock lock(forecastIO);
        forecastIO->SetWeatherForecast(call);
        return true;
    }
    if (Data == NULL || !forecastIO)
        return false;
    if (strcmp(Id, "GetCurrentWeather") == 0) {
        cServiceCurrentWeather* call = (cServiceCurrentWeather*) Data;
        bool ok = false;
        forecastIO->LockForecasts();
        ok = forecastIO->SetCurrentWeather(call);
        forecastIO->UnlockForecasts();
        return ok;
    }
    return false;
}

const char **cPluginWeatherforecast::SVDRPHelpPages(void) {
    return NULL;
}

cString cPluginWeatherforecast::SVDRPCommand(const char *Command, const char *Option, int &ReplyCode) {
    return NULL;
}

VDRPLUGINCREATOR(cPluginWeatherforecast); // Don't touch this!
