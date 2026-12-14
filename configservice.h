#ifndef __WEATHERFORECAST_CONFIGSERVICE_H
#define __WEATHERFORECAST_CONFIGSERVICE_H

#include <cmath>
#include "services.h"

// Validate only fields that the caller explicitly requests to change.
inline bool ValidWeatherConfigUpdate(const cServiceWeatherConfigUpdateV1 &update) {
    if (update.setLocation) {
        if (update.city.size() > 99 || update.city.find_first_of("\r\n") != std::string::npos ||
            update.city.find('\0') != std::string::npos ||
            !std::isfinite(update.latitude) || !std::isfinite(update.longitude) ||
            update.latitude < -90 || update.latitude > 90 ||
            update.longitude < -180 || update.longitude > 180)
            return false;
    }
    if (update.setInterval && (update.updateInterval < 10 || update.updateInterval > 1440))
        return false;
    if (update.replaceApiKey) {
        // Match the native setup field and OpenWeatherMap's key format;
        // reject characters which could alter a URL or setup-file entry.
        if (update.apiKey.empty() || update.apiKey.size() > 99 ||
            update.apiKey.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != std::string::npos)
            return false;
    }
    return true;
}

#endif
