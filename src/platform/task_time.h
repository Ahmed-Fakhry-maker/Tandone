#pragma once
#include "windows_util.h"
#include <cstdint>

namespace dayapp {
inline std::int64_t currentTime() {
    FILETIME value{}; GetSystemTimeAsFileTime(&value);
    ULARGE_INTEGER ticks{}; ticks.LowPart=value.dwLowDateTime; ticks.HighPart=value.dwHighDateTime;
    return static_cast<std::int64_t>(ticks.QuadPart / 10000000ULL) - 11644473600LL;
}
inline SYSTEMTIME localTaskTime(std::int64_t seconds) {
    ULARGE_INTEGER ticks{}; ticks.QuadPart=(static_cast<unsigned long long>(seconds)+11644473600ULL)*10000000ULL;
    FILETIME value{ticks.LowPart,ticks.HighPart}; SYSTEMTIME utc{}, local{};
    if (!FileTimeToSystemTime(&value,&utc) || !SystemTimeToTzSpecificLocalTime(nullptr,&utc,&local))
        throw std::invalid_argument("This task time cannot be displayed. Choose another date.");
    return local;
}
inline std::int64_t taskTimeFromLocal(SYSTEMTIME local) {
    local.wSecond=0; local.wMilliseconds=0;
    SYSTEMTIME utc{}, roundTrip{}; FILETIME value{};
    if (!TzSpecificLocalTimeToSystemTime(nullptr,&local,&utc) || !SystemTimeToFileTime(&utc,&value) ||
        !SystemTimeToTzSpecificLocalTime(nullptr,&utc,&roundTrip) ||
        roundTrip.wYear!=local.wYear || roundTrip.wMonth!=local.wMonth || roundTrip.wDay!=local.wDay ||
        roundTrip.wHour!=local.wHour || roundTrip.wMinute!=local.wMinute)
        throw std::invalid_argument("This local time is unavailable because the clocks change. Choose another time.");
    ULARGE_INTEGER ticks{}; ticks.LowPart=value.dwLowDateTime; ticks.HighPart=value.dwHighDateTime;
    return static_cast<std::int64_t>(ticks.QuadPart/10000000ULL)-11644473600LL;
}
inline std::wstring formattedTaskTime(std::int64_t seconds) {
    SYSTEMTIME local=localTaskTime(seconds); wchar_t date[128]{}, time[128]{};
    GetDateFormatW(LOCALE_USER_DEFAULT,DATE_SHORTDATE,&local,nullptr,date,128);
    GetTimeFormatW(LOCALE_USER_DEFAULT,TIME_NOSECONDS,&local,nullptr,time,128);
    return std::wstring(date)+L"  "+time;
}
}
