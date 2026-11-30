/*
   OpenWeatherOneCall.cpp v5.0.0
   copyright 2020 - Jessica Hershey
   www.github.com/JHershey69

   Open Weather Map - Weather Conditions
   For ESP32 Only
   Viva La Resistance

   REVISION HISTORY
   See User Manual
*/

// #define DEBUG_TO_SERIAL // If defined HTTP output send to serial monitor.
#ifdef DEBUG_TO_SERIAL
	#include <StreamUtils.h>  // Install: https://github.com/bblanchon/ArduinoStreamUtils
#endif

#include "OpenWeatherOneCall.h"
void dateTimeConversion(long _epoch, char *_buffer, int _format);

OpenWeatherOneCall::OpenWeatherOneCall()
{

}

// For setting API KEY *************
#define API_URL "&appid="

// For Current weather calls *************
#define DS_URL1 "https://api.openweathermap.org/data/4.0/onecall/current"

// For Air Quality calls current April 2024 still on 2.5 *************
#define AQ_URL1 "https://api.openweathermap.org/data/2.5/air_pollution?lat="
#define AQ_URL2 "&lon="


// For Hourly timeline calls (forecast and history) **********
#define TS_URL1 "https://api.openweathermap.org/data/4.0/onecall/timeline/1h"
#define TS_URL2 "&start="

// For Minute timeline calls **********
#define MI_URL1 "https://api.openweathermap.org/data/4.0/onecall/timeline/1min"

// For Daily timeline calls (forecast and history) **********
#define DA_URL1 "https://api.openweathermap.org/data/4.0/onecall/timeline/1day"
#define DA_URL2 "&start="

// For Weather Alert detail calls **********
#define AL_URL1 "https://api.openweathermap.org/data/4.0/onecall/alert/"

// For CITY Id calls
#define CI_URL1 "http://api.openweathermap.org/data/3.0/weather?id="

#define SIZEOF(a) sizeof(a)/sizeof(*a)

// Main Method for Weather API Call and Parsing
int OpenWeatherOneCall::parseWeather(void)
{
    int error_code = 0;

    if (WiFi.status() != WL_CONNECTED)
        {
            return 25;
        }

    if((USER_PARAM.OPEN_WEATHER_LATITUDE) || (USER_PARAM.OPEN_WEATHER_LONGITUDE))
        {
            error_code = OpenWeatherOneCall::getLocationInfo();
            if(error_code) return error_code;

            if(USER_PARAM.OPEN_WEATHER_HISTORY)  //If Historical Weather is requested, no CURRENT weather returned
                {
                    OpenWeatherOneCall::freeCurrentMem();
                    OpenWeatherOneCall::freeQualityMem();
                    OpenWeatherOneCall::freeForecastMem();
                    OpenWeatherOneCall::freeAlertMem();
                    OpenWeatherOneCall::freeHourMem();
                    OpenWeatherOneCall::freeMinuteMem();

                    error_code = OpenWeatherOneCall::createHistory();
                }
            else
                {    // Current waether call
                    OpenWeatherOneCall::freeHistoryMem();
                    error_code = OpenWeatherOneCall::createAQ();
                    if(error_code == 0) 
						{
							error_code = OpenWeatherOneCall::createCurrent();
						}
                }
        }
    else
        {
            error_code = 24; //Must set Latitude and Longitude somehow
        }

    return error_code;
}

int OpenWeatherOneCall::parseWeather(char* DKEY, char* GKEY, float SEEK_LATITUDE, float SEEK_LONGITUDE, bool SET_UNITS, int CITY_ID, int API_EXCLUDES, int GET_HISTORY)
{
    //Legacy calling Method for versions prior to v3.0.0

    OpenWeatherOneCall::setOpenWeatherKey(DKEY);
    if(SET_UNITS)
        {
            OpenWeatherOneCall::setUnits(METRIC);
        }
    OpenWeatherOneCall::setExcl(API_EXCLUDES);
    OpenWeatherOneCall::setHistory(GET_HISTORY);
    if(SEEK_LATITUDE && SEEK_LONGITUDE)
        {
            OpenWeatherOneCall::setLatLon(SEEK_LATITUDE,SEEK_LONGITUDE);
        }
    else if (CITY_ID)
        {
            OpenWeatherOneCall::setLatLon(CITY_ID);
        }
    else
        OpenWeatherOneCall::setLatLon();
    return OpenWeatherOneCall::parseWeather();
}

int OpenWeatherOneCall::setLatLon(float _LAT, float _LON)
{
    int error_code = 0;

    if(abs(_LAT) <= 90)
        {
            USER_PARAM.OPEN_WEATHER_LATITUDE = _LAT;
            location.LATITUDE = _LAT; //User copy
        }
    else
        error_code += 1;

    if(abs(_LON) <= 180)
        {
            USER_PARAM.OPEN_WEATHER_LONGITUDE = _LON;
            location.LONGITUDE = _LON; //User copy
        }
    else
        error_code += 2;

	return error_code;
}

int OpenWeatherOneCall::setLatLon(int _CITY_ID)
{
    char cityURL[110];

    sprintf(cityURL,"%s%d%s%s",CI_URL1,_CITY_ID,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);
    return OpenWeatherOneCall::parseCityCoordinates(cityURL);
}

int OpenWeatherOneCall::setLatLon(void)
{
    // IP address of NON-CELLULAR WiFi. Hotspots won't work properly.
    int error_code = 0;
    error_code = OpenWeatherOneCall::getIPLocation();
    if(error_code) return error_code;

    error_code = OpenWeatherOneCall::getIPAPILocation(_ipapiURL);
	return error_code;
}


int OpenWeatherOneCall::parseCityCoordinates(char* CTY_URL)
{
    int error_code = 0;
	
    HTTPClient http;
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(CTY_URL);
    int httpCode = http.GET();
    if(httpCode > 399)
        {
			http.end();
            return ( (httpCode == 404) ? 4 : 5);
        }

    JsonDocument doc;
#ifdef DEBUG_TO_SERIAL
	// Send copy of http data to serial port
	ReadLoggingStream loggingStream(http.getStream(), Serial);
	DeserializationError JSON_error = deserializeJson(doc, loggingStream);
	Serial.println("");
#else
	DeserializationError JSON_error = deserializeJson(doc, http.getStream()); // Increased stability
#endif

    http.end();
	if (JSON_error) 
		{
			Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
			return 25;
		}
		
    if(doc["coord"]["lon"])
        {
            USER_PARAM.OPEN_WEATHER_LONGITUDE = doc["coord"]["lon"]; // -74.2
        }
    else
        {
            error_code += 6;
        }

    if(doc["coord"]["lat"])
        {
            USER_PARAM.OPEN_WEATHER_LATITUDE = doc["coord"]["lat"]; // 39.95
        }
    else
        {
            error_code += 7;
        }
	return error_code;
}

int OpenWeatherOneCall::getIPLocation()
{
    HTTPClient http;
    http.begin("https://api64.ipify.org/ HTTP/1.1\r\nHost: api.ipify.org\r\n\r\n");

    int httpCode = http.GET();

    if(httpCode > 399)
        {
			http.end();
            return ( (httpCode == 404) ? 8 : 9);
        }

    int streamSize = http.getSize();
    char stringVarout[streamSize+1];

    String stringVarin = http.getString();
    strcpy(stringVarout,stringVarin.c_str());

    http.end();

    strncpy(_ipapiURL,"https://ipapi.co/",38);
    strcat(_ipapiURL,stringVarout);
    strcat(_ipapiURL,"/json/");

    return 0;
}

int OpenWeatherOneCall::getIPAPILocation(char* URL)
{
    HTTPClient http;
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(URL);
    int ipapi_httpCode = http.GET();

    if(ipapi_httpCode > 399)
        {
            http.end();
            return ( (ipapi_httpCode == 404) ? 10 : 11);
        }

    JsonDocument doc;

#ifdef DEBUG_TO_SERIAL
	// Send copy of http data to serial port
	ReadLoggingStream loggingStream(http.getStream(), Serial);
	DeserializationError JSON_error = deserializeJson(doc, loggingStream);
	Serial.println("");
#else
	DeserializationError JSON_error = deserializeJson(doc, http.getStream()); // Increased stability
#endif

    http.end();
	if (JSON_error) 
		{
			Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
			return 25;
		}

    strncpy(location.CITY,doc["city"],60); // "Lakewood"
    strncpy(location.STATE,doc["region_code"],2); // "NJ"
    strncpy(location.COUNTRY,doc["country_code"],3); // "US"
    USER_PARAM.OPEN_WEATHER_LATITUDE = doc["latitude"]; // 40.0881
    location.LATITUDE = doc["latitude"];
    USER_PARAM.OPEN_WEATHER_LONGITUDE = doc["longitude"]; // -74.1963
    location.LONGITUDE = doc["longitude"];
    return 0;
}


void OpenWeatherOneCall::initAPI(void)
{
    memset(USER_PARAM.OPEN_WEATHER_DKEY,0,1);
    USER_PARAM.OPEN_WEATHER_LATITUDE = 0.0;
    USER_PARAM.OPEN_WEATHER_LONGITUDE = 0.0;
    USER_PARAM.OPEN_WEATHER_UNITS = IMPERIAL;
    USER_PARAM.OPEN_WEATHER_EXCLUDES = 0;
    USER_PARAM.OPEN_WEATHER_HISTORY = 0;
}


int OpenWeatherOneCall::getLocationInfo()
{
static bool bDone = false ;

	if (bDone) return 0;
	bDone = true;
	
    int error_code = 0;

    char locationURL[200];

    sprintf(locationURL,"https://api.bigdatacloud.net/data/reverse-geocode-client/?latitude=%f&longitude=%f\0",USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE);
#ifdef DEBUG_TO_SERIAL
	Serial.printf("%s\n\r",locationURL);
#endif
    HTTPClient http;
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(locationURL);             //<------------ Connect to OpenWeatherMap

    int httpCode = http.GET();
    if (httpCode > 399) //<- Check for connect errors
        {
            http.end();
            if(httpCode == 401) return 17 ;
            else if(httpCode == 404) return 18;
			else return 19;
        }

    JsonDocument doc;
#ifdef DEBUG_TO_SERIAL
	// Send copy of http data to serial port
	ReadLoggingStream loggingStream(http.getStream(), Serial);
	DeserializationError JSON_error = deserializeJson(doc, loggingStream);
	Serial.println("");
#else
	DeserializationError JSON_error = deserializeJson(doc, http.getStream()); // Increased stability
#endif

    http.end();
	if (JSON_error) 
		{
			Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
			return 25;
		}

    if(doc["locality"])
        {
            strncpy(location.CITY,doc["locality"],60);
        }
    else
        {
            return 20;
        }

    if(doc["principalSubdivisionCode"])
        {
            strncpy(location.STATE,doc["principalSubdivisionCode"],10);
        }
    else
        {
            return 20;
        }

    if(doc["countryCode"])
        {
            strncpy(location.COUNTRY,doc["countryCode"],10);
        }
    else
        {
            return 20;
        }

    return 0;
}

int OpenWeatherOneCall::createHistory()
{
    int httpCode;
    int error_code = 0;
    char getURL[220];
    long tempEPOCH ;
    HTTPClient http;
    
    // if(USER_PARAM.OPEN_WEATHER_HISTORY > 5)
        // {
            // return 16;
        // }

    if(EpochTimeCallback != NULL) 
        {
            tempEPOCH = OpenWeatherOneCall::EpochTimeCallback();
        } 
    else 
        {
            //Gets Timestamp for EPOCH calculation below
            sprintf(getURL,"%s?lat=%.6f&lon=%.6f&units=IMPERIAL&appid=%s",DS_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,USER_PARAM.OPEN_WEATHER_DKEY);
#ifdef DEBUG_TO_SERIAL
			Serial.printf("%s\n\r",getURL);
#endif

            http.useHTTP10(true); // To enable http.getStream()
            http.begin(getURL);
            httpCode = http.GET();

            if (httpCode > 399)
                {
					http.end();
					if (httpCode == 401) return 22;
					if (httpCode == 429) return 25;
					return 21;
                }

            JsonDocument toc;
#ifdef DEBUG_TO_SERIAL
			// Send copy of http data to serial port
			ReadLoggingStream loggingStream(http.getStream(), Serial);
			DeserializationError JSON_error = deserializeJson(toc, loggingStream);
			Serial.println("");
#else
			DeserializationError JSON_error = deserializeJson(toc, http.getStream()); // Increased stability
#endif

			http.end();
			if (JSON_error) 
				{
					Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
					return 25;
				}

            JsonObject toc_current = toc["data"][0];
            tempEPOCH = toc_current["dt"]; // 1608323864
        } // End get tempEPOCH
    
    // Subtract the history number of days in seconds
    tempEPOCH = tempEPOCH - (86400 * USER_PARAM.OPEN_WEATHER_HISTORY);

    //Hourly timeline request to OWM
    sprintf(getURL,"%s?lat=%.6f&lon=%.6f%s%ld&units=%s%s%s",TS_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,TS_URL2,tempEPOCH,units,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);
#ifdef DEBUG_TO_SERIAL
	Serial.printf("%s\n\r",getURL);
#endif
    
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(getURL);
    httpCode = http.GET();

	if (httpCode > 399)
		{
			http.end();
			if (httpCode == 401) return 22;
			if (httpCode == 429) return 25;
			return 21;
		}

    JsonDocument doc;
#ifdef DEBUG_TO_SERIAL
	// Send copy of http data to serial port
	ReadLoggingStream loggingStream(http.getStream(), Serial);
	DeserializationError JSON_error = deserializeJson(doc, loggingStream);
	Serial.println("");
#else
	DeserializationError JSON_error = deserializeJson(doc, http.getStream()); // Increased stability
#endif

    http.end();
	if (JSON_error) 
		{
			Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
			return 25;
		}

    strncpy(location.timezone,doc["timezone"],50);
    location.timezoneOffset = doc["timezone_offset"];

    if(!history)
        {
            history = (struct HISTORICAL *)calloc(1,sizeof(struct HISTORICAL));
            if(history == NULL) return 23;
        }

    //Current in historical is the time of the request on that day
    JsonArray histrecords = doc["data"];
    if (histrecords.isNull() || histrecords.size() == 0) return 23;

    JsonObject current = OpenWeatherOneCall::closestRecord(histrecords,tempEPOCH);
    history[0].dayTime = current["dt"]; // 1607292481
    if(current["dt"])
        {
            long tempTime = current["dt"];
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,history[0].readableDateTime,USER_PARAM.OPEN_WEATHER_DATEFORMAT);
        }

    history[0].sunrise = current["sunrise"]; // 1607256309
    if(current["sunrise"])
        {
            long tempTime = current["sunrise"];
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,history[0].readableSunrise,USER_PARAM.OPEN_WEATHER_DATEFORMAT+4);
        }

    history[0].sunset = current["sunset"]; // 1607290280
    if(current["sunset"])
        {
            long tempTime = current["sunset"];
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,history[0].readableSunset,USER_PARAM.OPEN_WEATHER_DATEFORMAT+4);
        }

    history[0].temperature = current["temp"]; // 35.82
    history[0].apparentTemperature = current["feels_like"]; // 21.7
    history[0].pressure = current["pressure"]; // 1010
    history[0].humidity = current["humidity"]; // 51
    history[0].dewPoint = current["dew_point"]; // 20.88
    history[0].uvIndex = current["uvi"]; // 1.54
    history[0].cloudCover = current["clouds"]; // 1
    history[0].visibility = current["visibility"]; // 16093
    history[0].windSpeed = current["wind_speed"]; // 16.11
    history[0].windBearing = current["wind_deg"]; // 300
    history[0].windGust = current["wind_gust"]; // 24.16

    // New rain and snow =======================
    if(current["rain"]["1h"])
        {
			history[0].rainVolume = current["rain"]["1h"]; // To be checked?
            if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                {
                    history[0].rainVolume /= 25.4; // inch
                }
        } else history[0].rainVolume = 0;

    if(current["snow"])
        {
            history[0].snowVolume = current["snow"]["1h"]; // 95
			if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                {
                    history[0].snowVolume /= 25.4; // 95
                }
        } else history[0].snowVolume = 0;

    JsonObject cur_weather = current["weather"][0];
	history[0].id = cur_weather["id"]; // 800
	history[0].main = (char *)realloc(history[0].main,sizeof(char) * strlen(cur_weather["main"])+1);
	if(history[0].main == NULL) return 23;
	strncpy(history[0].main,cur_weather["main"],strlen(cur_weather["main"])+1);

	history[0].summary = (char *)realloc(history[0].summary,sizeof(char) * strlen(cur_weather["description"])+1);
	if(history[0].summary == NULL) return 23;
	strncpy(history[0].summary,cur_weather["description"],strlen(cur_weather["description"])+1);

	strncpy(history[0].icon,cur_weather["icon"],strlen(cur_weather["icon"])+1);
	dateTimeConversion(history[0].dayTime,history[0].weekDayName,9);

    //Daily timeline request to OWM
    sprintf(getURL,"%s?lat=%.6f&lon=%.6f&start=%ld&units=%s%s%s",DA_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,tempEPOCH,units,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);
#ifdef DEBUG_TO_SERIAL
	Serial.printf("%s\n\r",getURL);
#endif
    
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(getURL);
    httpCode = http.GET();

	if (httpCode > 399)
		{
			http.end();
			if (httpCode == 401) return 22;
			if (httpCode == 429) return 25;
			return 21;
		}

    JsonDocument daytotal;
#ifdef DEBUG_TO_SERIAL
	// Send copy of http data to serial port
	ReadLoggingStream loggingStream2(http.getStream(), Serial);
	JSON_error = deserializeJson(daytotal, loggingStream2);
	Serial.println("");
#else
	JSON_error = deserializeJson(daytotal, http.getStream()); // Increased stability
#endif

    http.end();
	if (JSON_error) 
		{
			Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
			return 25;
		}

	JsonObject histday = OpenWeatherOneCall::closestRecord(daytotal["data"],tempEPOCH);
	if (histday.isNull()) return 23;

	history[0].h12_cloudCover  = histday["clouds"];
	history[0].h12_humidity    = histday["humidity"];
	history[0].day_rainVolume  = histday["rain"];
	history[0].h12_pressure    = histday["pressure"];

	JsonObject histemp = histday["temp"];
	history[0].min_temperature = histemp["min"];
	history[0].max_temperature = histemp["max"];
	history[0].h00_temperature = histemp["night"];
	history[0].h06_temperature = histemp["morn"];
	history[0].h12_temperature = histemp["day"];
	history[0].h18_temperature = histemp["eve"];

	history[0].max_windSpeed   = histday["wind_speed"];
	history[0].max_windBearing = histday["wind_deg"];

    return 0;
}

int OpenWeatherOneCall::createAQ()
{
    char getURL[200];

    sprintf(getURL,"%s%.6f%s%.6f%s%s",AQ_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,AQ_URL2,USER_PARAM.OPEN_WEATHER_LONGITUDE,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);
#ifdef DEBUG_TO_SERIAL
	Serial.printf("%s\n\r",getURL);
#endif

    HTTPClient http;
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(getURL);
    int httpCode = http.GET();

	if (httpCode > 399)
		{
			http.end();
			if (httpCode == 401) return 22;
			if (httpCode == 429) return 25;
			return 21;
		}

    JsonDocument doc;
#ifdef DEBUG_TO_SERIAL
	// Send copy of http data to serial port
	ReadLoggingStream loggingStream(http.getStream(), Serial);
	DeserializationError JSON_error = deserializeJson(doc, loggingStream);
	Serial.println("");
#else
	DeserializationError JSON_error = deserializeJson(doc, http.getStream()); // Increased stability
#endif

    http.end();
	if (JSON_error) 
		{
			Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
			return 25;
		}
    doc.shrinkToFit();

    if(!quality) { // Avoid memory leak
        quality = (struct airQuality *)calloc(1,sizeof(struct airQuality));
        if(quality == NULL) return 23;
    }

    float coord_lon = doc["coord"]["lon"]; // -74.1975
    float coord_lat = doc["coord"]["lat"]; // 39.9533

    JsonObject list_0 = doc["list"][0];

    quality -> aqi = list_0["main"]["aqi"]; // 2

    JsonObject list_0_components = list_0["components"];
    quality -> co = list_0_components["co"]; // 230.31
    quality -> no = list_0_components["no"]; // 0.43
    quality -> no2 = list_0_components["no2"]; // 1.69
    quality -> o3 = list_0_components["o3"]; // 100.14
    quality -> so2 = list_0_components["so2"]; // 0.88
    quality -> pm2_5 = list_0_components["pm2_5"]; // 0.76
    quality -> pm10 = list_0_components["pm10"]; // 1.04
    quality -> nh3 = list_0_components["nh3"]; // 0.43

    quality -> dayTime = list_0["dt"]; // 1615838400
	dateTimeConversion(quality->dayTime+location.timezoneOffset,quality->readableDateTime,USER_PARAM.OPEN_WEATHER_DATEFORMAT);

    return 0;
}

int OpenWeatherOneCall::fetchJSON(const char* URL, JsonDocument& doc)
{
    HTTPClient http;
    http.useHTTP10(true); // To enable http.getStream()
    http.begin(URL);
    int httpCode = http.GET();

    if (httpCode > 399)
        {
            http.end();
            if (httpCode == 401) return 22;
            if (httpCode == 429) return 25;
            return 21;
        }

#ifdef DEBUG_TO_SERIAL
    // Send copy of http data to serial port
    ReadLoggingStream loggingStream(http.getStream(), Serial);
    DeserializationError JSON_error = deserializeJson(doc, loggingStream);
    Serial.println("");
#else
    DeserializationError JSON_error = deserializeJson(doc, http.getStream()); // Increased stability
#endif

    http.end();
    if (JSON_error)
        {
            Serial.printf("deserializeJson() failed: %s\n\r",JSON_error.c_str());
            return 25;
        }

    return 0;
}

void OpenWeatherOneCall::extractTimezone(JsonDocument& doc)
{
    if (doc["timezone"])
        {
            strncpy(location.timezone,doc["timezone"],50);
            location.timezoneOffset = doc["timezone_offset"];
        }
}

JsonObject OpenWeatherOneCall::closestRecord(JsonArray records, long target)
{
    JsonObject best = records[0];
    if (best.isNull()) return best;

    long bestDiff = labs((long)best["dt"] - target);

    for (JsonObject record : records)
        {
            long diff = labs((long)record["dt"] - target);
            if (diff < bestDiff)
                {
                    best = record;
                    bestDiff = diff;
                }
        }

    return best;
}

int OpenWeatherOneCall::fetchCurrent()
{
    char getURL[220];
    sprintf(getURL,"%s?lat=%.6f&lon=%.6f&lang=%s&units=%s%s%s",DS_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,USER_PARAM.OPEN_WEATHER_LANGUAGE,units,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);
#ifdef DEBUG_TO_SERIAL
    Serial.printf("%s\n\r",getURL);
#endif

    JsonDocument doc;
    int error_code = OpenWeatherOneCall::fetchJSON(getURL, doc);
    if (error_code) return error_code;
    doc.shrinkToFit();

    if (doc["timezone"] == NULL) return 23;
    OpenWeatherOneCall::extractTimezone(doc);

    NUM_ALERT_IDS = 0;

    JsonObject currently = doc["data"][0];
    if (!currently) return 23;

    if(!current)
        {
            current = (struct nowData *)calloc(1,sizeof(struct nowData));
            if(current == NULL) return 23;
        }

    current->dayTime = currently["dt"]; // 1586781931

    if(currently["dt"])
        {
            long tempTime = currently["dt"];
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,current->readableDateTime,USER_PARAM.OPEN_WEATHER_DATEFORMAT);
            dateTimeConversion(tempTime,current->readableWeekdayName,9);
        }

    current->sunriseTime = currently["sunrise"]; // 1612267442

    if(currently["sunrise"])
        {
            long tempTime = currently["sunrise"];
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,current->readableSunrise,USER_PARAM.OPEN_WEATHER_DATEFORMAT+4);
        }

    current->sunsetTime = currently["sunset"]; // 1612304218

    if(currently["sunset"])
        {
            long tempTime = currently["sunset"];
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,current->readableSunset,USER_PARAM.OPEN_WEATHER_DATEFORMAT+4);
        }

    current->temperature = currently["temp"]; // 287.59
    current->apparentTemperature = currently["feels_like"]; // 281.42
    current->pressure = currently["pressure"]; // 1011
    current->humidity = currently["humidity"]; // 93
    current->dewPoint = currently["dew_point"]; // 286.47
    current->uvIndex = currently["uvi"]; // 6.31
    current->cloudCover = currently["clouds"]; // 90
    current->visibility = currently["visibility"]; // 8047
    current->windSpeed = currently["wind_speed"]; // 10.3
    current->windBearing = currently["wind_deg"]; // 170

    if(currently["wind_gust"])
        {
            current->windGust = currently["wind_gust"];
        }

    if(currently["snow"]["1h"])
        {
            current->snowVolume = currently["snow"]["1h"]; // 95
            if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                {
                    current->snowVolume /= 25.4; // 95
                }
        } else current->snowVolume = 0;

    if(currently["rain"]["1h"])
        {
            current->rainVolume = currently["rain"]["1h"]; // checked needs 1h
            if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                {
                    current->rainVolume /= 25.4; // mm to inch
                }
        } else current->rainVolume = 0;

    if (currently["weather"][0]["id"])
        {
            current->id = currently["weather"][0]["id"];
        }

    if(currently["weather"][0]["main"])
        {
            current->main = (char *)realloc(current->main,sizeof(char) * strlen(currently["weather"][0]["main"])+1);
            if(current->main == NULL) return 23;
            strncpy(current->main,currently["weather"][0]["main"],strlen(currently["weather"][0]["main"])+1);
        }

    if(currently["weather"][0]["description"])
        {
            current->summary = (char *)realloc(current->summary,sizeof(char) * strlen(currently["weather"][0]["description"])+1);
            if(current->summary == NULL) return 23;
            strncpy(current->summary,currently["weather"][0]["description"],strlen(currently["weather"][0]["description"])+1);
        }

    strncpy(current->icon,currently["weather"][0]["icon"],strlen(currently["weather"][0]["icon"])+1);

    JsonArray currentAlerts = currently["alerts"];
    if (!currentAlerts.isNull())
        {
            for (JsonVariant alertID : currentAlerts)
                {
                    if (NUM_ALERT_IDS >= MAX_ALERT_IDS) break;
                    const char* id = alertID.as<const char*>();
                    if (id)
                        {
                            strncpy(alertIDList[NUM_ALERT_IDS],id,127);
                            alertIDList[NUM_ALERT_IDS][127] = '\0';
                            NUM_ALERT_IDS++;
                        }
                }
        }

    return 0;
}

int OpenWeatherOneCall::parseHourRecord(struct HOURLY* hourRecord, JsonObject record)
{
    hourRecord->dayTime = record["dt"]; // 1604336400
    hourRecord->temperature = record["temp"]; // 46.58
    hourRecord->apparentTemperature = record["feels_like"]; // 28.54
    hourRecord->pressure = record["pressure"]; // 1015
    hourRecord->humidity = record["humidity"]; // 31
    hourRecord->dewPoint = record["dew_point"]; // 19.2
    hourRecord->cloudCover = record["clouds"]; // 20
    hourRecord->visibility = record["visibility"]; // 10000
    hourRecord->windSpeed = record["wind_speed"]; // 22.77
    hourRecord->windBearing = record["wind_deg"]; // 300

    if(record["snow"]["1h"])
        {
            hourRecord->snowVolume = record["snow"]["1h"]; // 95
            if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                {
                    hourRecord->snowVolume /= 25.4; // to inch
                }
        } else hourRecord->snowVolume = 0;

    if(record["rain"]["1h"])
        {
            hourRecord->rainVolume = record["rain"]["1h"]; // checked need 1h
            if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                {
                    hourRecord->rainVolume /= 25.4; // inch
                }
        } else hourRecord->rainVolume = 0;

    JsonObject record_weather_0 = record["weather"][0];
    hourRecord->id = record_weather_0["id"]; // 801
    if(record_weather_0["main"])
        {
            hourRecord->main = (char *)realloc(hourRecord->main,sizeof(char) * strlen(record_weather_0["main"])+2);
            if(hourRecord->main == NULL) return 23;
            strncpy(hourRecord->main,record_weather_0["main"],strlen(record_weather_0["main"])+1);
        }

    if(record_weather_0["description"])
        {
            hourRecord->summary = (char *)realloc(hourRecord->summary,sizeof(char) * strlen(record_weather_0["description"])+2);
            if(hourRecord->summary == NULL) return 23;
            strncpy(hourRecord->summary,record_weather_0["description"],strlen(record_weather_0["description"])+1);
        }

    strncpy(hourRecord->icon,record_weather_0["icon"],strlen(record_weather_0["icon"])+1);

    hourRecord->pop = record["pop"]; // 0

    return 0;
}

int OpenWeatherOneCall::fetchHourly()
{
    char getURL[220];
    sprintf(getURL,"%s?lat=%.6f&lon=%.6f&lang=%s&units=%s%s%s",TS_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,USER_PARAM.OPEN_WEATHER_LANGUAGE,units,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);

    if(!hour)
        {
            hour = (struct HOURLY *)calloc(48, sizeof(struct HOURLY));
            if(hour == NULL) return 23;
        }

    int h = 0;

    for(int page = 0; page < 3 && h < 48; page++)
        {
            JsonDocument doc;
            int error_code = OpenWeatherOneCall::fetchJSON(getURL, doc);
            if (error_code) return error_code;
            doc.shrinkToFit();

            OpenWeatherOneCall::extractTimezone(doc);

            JsonArray hourly = doc["data"];
            if (hourly.isNull()) return 23;

            for (JsonObject hourly_0 : hourly)
                {
                    if (h >= 48) break;
                    error_code = OpenWeatherOneCall::parseHourRecord(&hour[h],hourly_0);
                    if (error_code) return error_code;
                    h++;
                }

            const char* next = doc["next"];
            if (next == NULL || strlen(next) >= sizeof(getURL)) break;
            strcpy(getURL,next);
        }

    return 0;
}

int OpenWeatherOneCall::fetchDaily()
{
    char getURL[220];
    sprintf(getURL,"%s?lat=%.6f&lon=%.6f&lang=%s&units=%s%s%s",DA_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,USER_PARAM.OPEN_WEATHER_LANGUAGE,units,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);

    if(!forecast)
        {
            forecast = (struct futureData *)calloc(8,sizeof(struct futureData));
            if(forecast == NULL) return 23;
        }

    JsonDocument doc;
    int error_code = OpenWeatherOneCall::fetchJSON(getURL, doc);
    if (error_code) return error_code;
    doc.shrinkToFit();

    OpenWeatherOneCall::extractTimezone(doc);

    JsonArray daily = doc["data"];
    if (daily.isNull()) return 23;

    for (int x = 0; x < 8; x++)
        {
            if (daily[x].isNull()) break;

            forecast[x].dayTime = daily[x]["dt"]; // 1586793600

            if(daily[x]["dt"])
                {
                    long tempTime = daily[x]["dt"];
                    tempTime += location.timezoneOffset;
                    dateTimeConversion(tempTime,forecast[x].readableDateTime,USER_PARAM.OPEN_WEATHER_DATEFORMAT);
                }

            forecast[x].sunriseTime = daily[x]["sunrise"]; // 1586773262

            if(daily[x]["sunrise"])
                {
                    long tempTime = daily[x]["sunrise"];
                    tempTime += location.timezoneOffset;
                    dateTimeConversion(tempTime,forecast[x].readableSunrise,USER_PARAM.OPEN_WEATHER_DATEFORMAT+4);
                }

            forecast[x].sunsetTime = daily[x]["sunset"]; // 1586820773

            if(daily[x]["sunset"])
                {
                    long tempTime = daily[x]["sunset"];
                    tempTime += location.timezoneOffset;
                    dateTimeConversion(tempTime,forecast[x].readableSunset,USER_PARAM.OPEN_WEATHER_DATEFORMAT+4);
                }

            forecast[x].temperatureDay = daily[x]["temp"]["day"]; // 288.74
            forecast[x].temperatureLow = daily[x]["temp"]["min"]; // 286.56
            forecast[x].temperatureHigh = daily[x]["temp"]["max"]; // 293.23
            forecast[x].temperatureNight = daily[x]["temp"]["night"]; // 286.56
            forecast[x].temperatureEve = daily[x]["temp"]["eve"]; // 293.23
            forecast[x].temperatureMorn = daily[x]["temp"]["morn"]; // 286.56

            forecast[x].apparentTemperatureHigh = daily[x]["feels_like"]["day"]; // 280.11
            forecast[x].apparentTemperatureLow = daily[x]["feels_like"]["night"]; // 280.29
            forecast[x].apparentTemperatureEve = daily[x]["feels_like"]["eve"]; // 280.11
            forecast[x].apparentTemperatureMorn = daily[x]["feels_like"]["morn"]; // 280.29

            forecast[x].pressure = daily[x]["pressure"]; // 1006
            forecast[x].humidity = daily[x]["humidity"]; // 91
            forecast[x].dewPoint = daily[x]["dew_point"]; // 287.28
            forecast[x].windSpeed = daily[x]["wind_speed"]; // 14.2

            if(daily[x]["wind_gust"])
                {
                    forecast[x].windGust = daily[x]["wind_gust"];
                }

            forecast[x].windBearing = daily[x]["wind_deg"]; // 180

            forecast[x].id = daily[x]["weather"][0]["id"]; // 800

            if(daily[x]["weather"][0]["main"])
                {
                    forecast[x].main = (char *)realloc(forecast[x].main,sizeof(char) * strlen(daily[x]["weather"][0]["main"])+1);
                    if(forecast[x].main == NULL) return 23;
                    strncpy(forecast[x].main,daily[x]["weather"][0]["main"],strlen(daily[x]["weather"][0]["main"])+1);
                }

            if(daily[x]["weather"][0]["description"])
                {
                    forecast[x].summary = (char *)realloc(forecast[x].summary,sizeof(char) * strlen(daily[x]["weather"][0]["description"])+1);
                    if(forecast[x].summary == NULL) return 23;
                    strncpy(forecast[x].summary,daily[x]["weather"][0]["description"],strlen(daily[x]["weather"][0]["description"])+1);
                }
            strncpy(forecast[x].icon,daily[x]["weather"][0]["icon"],strlen(daily[x]["weather"][0]["icon"])+1);

            forecast[x].cloudCover = daily[x]["clouds"]; // 95
            forecast[x].pop = daily[x]["pop"]; // 95

            if(daily[x]["rain"])
                {
                    forecast[x].rainVolume = daily[x]["rain"]; // daily total

                    if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                        {
                            forecast[x].rainVolume /= 25.4; // Inch
                        }
                } else forecast[x].rainVolume = 0; // 95

            if(daily[x]["snow"])
                {
                    forecast[x].snowVolume = daily[x]["snow"]; // 95

                    if(USER_PARAM.OPEN_WEATHER_UNITS == IMPERIAL)
                        {
                            forecast[x].snowVolume /= 25.4; // 95
                        }
                } else forecast[x].snowVolume = 0;

            forecast[x].uvIndex = daily[x]["uvi"]; // 6.31
            dateTimeConversion(forecast[x].dayTime,forecast[x].weekDayName,9);
        }

    return 0;
}

int OpenWeatherOneCall::fetchMinutely()
{
    char getURL[220];
    sprintf(getURL,"%s?lat=%.6f&lon=%.6f&lang=%s&units=%s%s%s",MI_URL1,USER_PARAM.OPEN_WEATHER_LATITUDE,USER_PARAM.OPEN_WEATHER_LONGITUDE,USER_PARAM.OPEN_WEATHER_LANGUAGE,units,API_URL,USER_PARAM.OPEN_WEATHER_DKEY);

    if(!minute)
        {
            minute = (struct MINUTELY *)calloc(61, sizeof(struct MINUTELY));
            if(minute == NULL) return 23;
        }

    JsonDocument doc;
    int error_code = OpenWeatherOneCall::fetchJSON(getURL, doc);
    if (error_code) return error_code;
    doc.shrinkToFit();

    OpenWeatherOneCall::extractTimezone(doc);

    JsonArray minutely = doc["data"];
    if (minutely.isNull()) return 23;

    int x = 0;

    for (JsonObject minute_0 : minutely)
        {
            if (x >= 61) break;
            minute[x].dayTime = minute_0["dt"];
            minute[x].precipitation = minute_0["precipitation"]; // 0
            x++;
        }

    return 0;
}

int OpenWeatherOneCall::fetchAlerts()
{
    OpenWeatherOneCall::freeAlertMem();

    if (NUM_ALERT_IDS == 0) return 0;

    alert = (struct ALERTS *)calloc(NUM_ALERT_IDS, sizeof(struct ALERTS));
    if(alert == NULL) return 23;
    MAX_NUM_ALERTS = NUM_ALERT_IDS;

    char getURL[220];

    for(int x = 0; x < NUM_ALERT_IDS; x++)
        {
            sprintf(getURL,"%s%s?appid=%s",AL_URL1,alertIDList[x],USER_PARAM.OPEN_WEATHER_DKEY);
#ifdef DEBUG_TO_SERIAL
            Serial.printf("%s\n\r",getURL);
#endif
            JsonDocument doc;
            int error_code = OpenWeatherOneCall::fetchJSON(getURL, doc);
            if (error_code) return error_code;

            const char* aid = doc["id"];
            if(aid)
                {
                    alert[x].id = (char *)malloc(sizeof(char) * strlen(aid)+1);
                    if(alert[x].id == NULL) return 23;
                    strncpy(alert[x].id,aid,strlen(aid)+1);
                }

            if(doc["sender_name"])
                {
                    alert[x].senderName = (char *)malloc(sizeof(char) * strlen(doc["sender_name"])+1);
                    if(alert[x].senderName == NULL) return 23;
                    strncpy(alert[x].senderName,doc["sender_name"],strlen(doc["sender_name"])+1);
                }

            if(doc["event"])
                {
                    alert[x].event = (char *)malloc(sizeof(char) * strlen(doc["event"])+1);
                    if(alert[x].event == NULL) return 23;
                    strncpy(alert[x].event,doc["event"],strlen(doc["event"])+1);
                }

            const char* description = NULL;
            if(doc["description"].is<JsonArray>())
                {
                    for (JsonObject lang : doc["description"].as<JsonArray>())
                        {
                            if (description == NULL) description = lang["description"];
                            if (strncmp(lang["language"] | "", "en", 2) == 0)
                                {
                                    description = lang["description"];
                                    break;
                                }
                        }
                }
            else description = doc["description"];

            if(description)
                {
                    alert[x].summary = (char *)malloc(sizeof(char) * strlen(description)+1);
                    if(alert[x].summary == NULL) return 23;
                    strncpy(alert[x].summary,description,strlen(description)+1);
                }

            long tempTime = doc["start"];
            alert[x].alertStart = tempTime;
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,alert[x].startInfo,USER_PARAM.OPEN_WEATHER_DATEFORMAT);

            tempTime = doc["end"];
            alert[x].alertEnd = tempTime;
            tempTime += location.timezoneOffset;
            dateTimeConversion(tempTime,alert[x].endInfo,USER_PARAM.OPEN_WEATHER_DATEFORMAT);
        }

    return 0;
}

int OpenWeatherOneCall::createCurrent()
{
    int error_code = 0;

    exclude.all_excludes = (uint8_t)(USER_PARAM.OPEN_WEATHER_EXCLUDES & 0x1F);
    NUM_ALERT_IDS = 0;

    if(exclude.current)
        {
            OpenWeatherOneCall::freeCurrentMem();
        }
    else
        {
            error_code = OpenWeatherOneCall::fetchCurrent();
        }
    if (error_code) return error_code;

    if(exclude.daily)
        {
            OpenWeatherOneCall::freeForecastMem();
        }
    else
        {
            error_code = OpenWeatherOneCall::fetchDaily();
        }
    if (error_code) return error_code;

    if(exclude.hourly)
        {
            OpenWeatherOneCall::freeHourMem();
        }
    else
        {
            error_code = OpenWeatherOneCall::fetchHourly();
        }
    if (error_code) return error_code;

    if(exclude.minutely)
        {
            OpenWeatherOneCall::freeMinuteMem();
        }
    else
        {
            error_code = OpenWeatherOneCall::fetchMinutely();
        }
    if (error_code) return error_code;

    if(exclude.alerts)
        {
            OpenWeatherOneCall::freeAlertMem();
        }
    else
        {
            error_code = OpenWeatherOneCall::fetchAlerts();
        }

    return error_code;
}

int OpenWeatherOneCall::setOpenWeatherKey(char* owKey)
{
    if((strlen(owKey) < 25) || (strlen(owKey) > 64)) return 12;
    strncpy(USER_PARAM.OPEN_WEATHER_DKEY,owKey,65);
    return 0;
}

int OpenWeatherOneCall::setExcl(int _EXCL)
{
    if((_EXCL > 31) || (_EXCL <= 0))
        {
            USER_PARAM.OPEN_WEATHER_EXCLUDES = 0;
            return 14;
        }
    else
        USER_PARAM.OPEN_WEATHER_EXCLUDES = _EXCL;

    return 0;
}

int OpenWeatherOneCall::setUnits(int _UNIT)
{
    if((_UNIT > KELVIN) or (_UNIT < 0))
        {
            return 15;
        }
    USER_PARAM.OPEN_WEATHER_UNITS = _UNIT;

    switch(_UNIT)
        {
        case KELVIN:
            strcpy(units,"standard");
            break;
        case IMPERIAL:
            strcpy(units,"imperial");
            break;
        case METRIC:
            strcpy(units,"metric");
            break;
        default :
            strcpy(units,"imperial");
        }

    return 0;
}

int OpenWeatherOneCall::setHistory(int _HIS)
{
    if(_HIS > 7)
        {
            return 16;
        }
    USER_PARAM.OPEN_WEATHER_HISTORY = _HIS;

    return 0;
}

int OpenWeatherOneCall::setDateTimeFormat(int _DTF)
{
    if(_DTF > 4)
        return 16;
    USER_PARAM.OPEN_WEATHER_DATEFORMAT = _DTF;
    return 0;
}

// free routines

void OpenWeatherOneCall::freeCurrentMem(void)
{
    if(current)
        {
            if(current->summary) free(current->summary);
            if(current->main)     free(current->main);
            free(current);
            current = NULL;
        }
}

void OpenWeatherOneCall::freeForecastMem(void)
{
    if(forecast)
        {
            for( int x = 8; x > 0; x--)
                {
                    if (forecast[x-1].summary) free(forecast[x-1].summary);
                    if (forecast[x-1].main)    free(forecast[x-1].main);
                }
            free(forecast);
            forecast = NULL;
        }
}

void OpenWeatherOneCall::freeHistoryMem(void)
{
    if(history)
        {
			if (history[0].summary) free(history[0].summary);
			if (history[0].main);   free(history[0].main);
            free(history);
            history = NULL;
        }
}

void OpenWeatherOneCall::freeAlertMem(void)
{
    if(alert)
        {
            for( int x = MAX_NUM_ALERTS; x > 0; x--)
                {    // Free all char pointers
                    if (alert[x-1].id)            free(alert[x-1].id);
                    if (alert[x-1].senderName)     free(alert[x-1].senderName);
                    if (alert[x-1].event)         free(alert[x-1].event);
                    if (alert[x-1].summary)        free(alert[x-1].summary);
                }
            free(alert);
            alert = NULL;
        }
    MAX_NUM_ALERTS = 0 ;
}

void OpenWeatherOneCall::freeHourMem(void)
{
    if(hour)
        {
            for( int x = 48; x > 0; x--)
                {
                    if (hour[x-1].summary) free(hour[x-1].summary);
                    if (hour[x-1].main)    free(hour[x-1].main);
                }
            free(hour);
            hour = NULL;
        }
}

void OpenWeatherOneCall::freeMinuteMem(void)
{
    if(minute)
        {
            free(minute);
            minute = NULL;
        }
}

void OpenWeatherOneCall::freeQualityMem(void)
{
    if(quality)
        {
            free(quality);
            quality = NULL;
        }
}

char* OpenWeatherOneCall::getErrorMsgs(int _errMsg)
{
    if((_errMsg > SIZEOF(errorMsgs)) || (_errMsg < 1))
        return (char *)"Error Number Out of RANGE";
    strcpy_P(buffer, (char*)pgm_read_dword(&(errorMsgs[_errMsg - 1])));
    return buffer;
}


OpenWeatherOneCall::~OpenWeatherOneCall()
{
    OpenWeatherOneCall::freeCurrentMem();
    OpenWeatherOneCall::freeForecastMem();
    OpenWeatherOneCall::freeAlertMem();
    OpenWeatherOneCall::freeHourMem();
    OpenWeatherOneCall::freeMinuteMem();
    OpenWeatherOneCall::freeHistoryMem();
    OpenWeatherOneCall::freeQualityMem();
}

// Allow application to use it's own Epochtime
void OpenWeatherOneCall::getEpochTime(std::function<long()> callable){
    EpochTimeCallback = callable;
}

// Looks like this is the end
