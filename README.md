# vdr-plugin-weatherforecast

This is a "plugin" for the Video Disk Recorder (VDR).

| | |
|---|---|
| Written by | Louis Braun <louis.braun@gmx.de> |
| Maintained by | horchi (port to OpenWeatherMap) |
| Latest version | <https://github.com/horchi/vdr-plugin-weatherforecast> |

This is a clone of the original plugin (projects.vdr-developer.org, later
github.com/vdr-projects). Since forecast.io (Dark Sky) does not exist anymore,
the plugin was ported to OpenWeatherMap.

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
See the file [COPYING](COPYING) for more information.

## Description

WeatherForecast provides a weather forecast (who'd have thought? ;) ) based on
OpenWeatherMap data (current weather and the 5 day / 3 hour forecast).

## Requirements

- VDR 1.7.x
- libSkindesignerAPI (see skindesigner README for installation procedure)
- libcurl
- jansson
- an OpenWeatherMap API Key (free: <https://openweathermap.org/price>)

## Installation

To download the plugin from the GIT repository, do a

```sh
git clone https://github.com/horchi/vdr-plugin-weatherforecast.git
```

Install the plugin depending on your used distribution.

## Configuration

The plugin has no startup parameters. During first startup of the plugin
(and everytime the VDR setup parameter `weatherforecast.city` is empty)
automatically an online lookup is done to detect your location (city, longitude,
latitude) by your used public ip. The latitude and longitude results are used
by the plugin to fetch appropriate data from OpenWeatherMap. The city is just
used for displaying purposes.

City, longitude and latitude are stored and can be adapted manually in the plugin
setup menu. A changed location or API Key is fetched within a minute.

### OpenWeatherMap API Key

The OpenWeatherMap API Key has to be configured in the plugin setup (or as
`weatherforecast.userapikey` in `setup.conf`), without it no forecast is fetched.

How to get the API Key:

1. Create a free account at <https://home.openweathermap.org/users/sign_up>
   and confirm the email address
2. Open <https://home.openweathermap.org/api_keys>, a key named "Default" is
   created automatically (you can also generate an own one there)
3. Copy the key into the plugin setup "OpenWeatherMap API Key"

The free plan (<https://openweathermap.org/price>) is sufficient, the plugin only
uses the "Current Weather" and the "5 Day / 3 Hour Forecast" API. A new key may
take up to a few hours until it is activated, until then OpenWeatherMap answers
with "Invalid API key" (see syslog).

### Setup parameters

| Parameter | Setup menu | Description |
|---|---|---|
| `weatherforecast.city` | City | name of the place, for displaying only |
| `weatherforecast.lat` | Latitude | latitude of the location |
| `weatherforecast.lon` | Longitude | longitude of the location |
| `weatherforecast.userapikey` | OpenWeatherMap API Key | the API Key (required) |
| `weatherforecast.updateinterval` | Update Interval [min] | 10 - 1440 minutes, default 30 |

### Cache

The results from OpenWeatherMap are cached in

```
<PLUGINCACHEDIR>/weatherforecast/weather.json
```

and refreshed after the update interval. Each refresh needs two API calls
(current weather and forecast).

### Data

The forecast of OpenWeatherMap comes in 3 hour steps, so the "next 48 hours"
contain 16 steps, the daily forecast is summarized from the steps of each day
(5 to 6 days).

- Ozone is not provided by OpenWeatherMap and always 0
- Wind speed is given in km/h
- The precipitation intensity is the amount (mm = l/qm) of the period
  (current: last hour, step: 3 hours, day: whole day)

## Usage

The plugin provides three different menus: "current weather", "next 48 hours"
and "next 5 days". Additionally the plugin provides a service interface so that
skins and other plugins are able to achieve weather data from the plugin.

Even if the plugin runs with every skin, best results can be reached by using a
skindesigner skin which implements the weather plugin templates.
