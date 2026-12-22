#pragma once
#include "windows_util.h"
#include "../domain/prayer_times.h"
#include "../application/prayer_reminder.h"
#include <vector>

namespace dayapp { namespace prayer {
struct City {
    int id=0;
    std::wstring name,zone;
    std::string country;
    double latitude=0,longitude=0;
};
struct Preference {
    City city;
    Method method=Automatic;
    bool hanafi=false;
    int reminderMinutes=15;
    ReminderState reminders{};
    // The city follows the computer's Windows location instead of a hand-picked city.
    bool automatic=false;
    Settings settings() const {
        return {city.latitude,city.longitude,method==Automatic?methodFor(city.country):method,hanafi};
    }
};
std::vector<City> findCities(const std::wstring& search);
// The offline city closest to a position, for locations reported by Windows. Distance in km.
City nearestCity(double latitude,double longitude,double* distanceKm=nullptr);
Preference loadPreference(const std::wstring& file);
void savePreference(const std::wstring& file,const Preference& choice);
void savePrayerDelivery(const std::wstring& file,int index,std::int64_t utc);

class CityClock {
    // DYNAMIC_TIME_ZONE_INFORMATION layout for the older MinGW SDK.
    struct Zone {
        TIME_ZONE_INFORMATION rules;
        WCHAR key[128];
        BOOLEAN disabled;
    } zone{};
public:
    void select(const std::wstring& name);
    SYSTEMTIME local(std::int64_t utcSeconds) const;
};
} }
