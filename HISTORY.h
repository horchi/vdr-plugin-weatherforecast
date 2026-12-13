/*
 * -------------------------------------------
 * weatherforecast Plugin - Revision History
 * -------------------------------------------
 *
 */

#define _VERSION     "0.3.2"
#define VERSION_DATE "13.12.2026"

#ifdef GIT_REV
#  define VERSION _VERSION "-GIT" GIT_REV
#else
#  define VERSION _VERSION
#endif

/*
 * --------------------------------------------

2026-12-13: version 0.3.2 (horchi)
   - added:  service Weatherforecast-GetForecast-v1.0 for other plugins (PR #1 by hotzenplotz5)
   - added:  sunrise and sunset in the forecast service

2026-12-13: version 0.3.1 (horchi)
   - change: removed unused deprecated curl POST functions (compiler warnings)
   - added:  contrib/weatherforecast.conf for /etc/vdr/conf.avail
   - change: po file only updated if more than the POT-Creation-Date changed, extended .gitignore

2026-12-13: version 0.3.0 - begin of clone (horchi)
   - change: now a clone in the horchi repository (https://github.com/horchi/vdr-plugin-weatherforecast)
   - change: OpenWeatherMap instead of forecast.io (no longer available), own API key required
   - change: update interval in minutes, daily forecast summarized for 5 days
   - added:  versioning by HISTORY.h and git targets in Makefile

2016-01-26: version 0.2.0
   - adaptions skindesigner 0.8.0

2015-04-12: version 0.1.1
   - adapted makefile for LCLBLD

2015-04-03: version 0.1.0
   - adapted README

2015-03-12: version 0.0.3
   - introduced libskindesignerapi

2015-01-17: version 0.0.2
   - adapted libskindesigner

2015-01-15: version 0.0.1
   - Initial revision.
   - Added possibility to use own API Key, with own API Key
     it is possible to configure individual cache duration
     of forecast

 * --------------------------------------------
 */
