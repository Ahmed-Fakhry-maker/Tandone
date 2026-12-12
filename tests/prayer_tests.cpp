#include "../src/platform/prayer_location.h"
#include "../src/platform/task_time.h"
#include <iostream>

using namespace dayapp;
using namespace dayapp::prayer;
using civil::gregorianDay;
void expect(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
std::int64_t midnight(int day) {
    return static_cast<std::int64_t>(day-gregorianDay({1970,1,1}))*86400;
}
void calculations() {
    int day=gregorianDay({2026,12,12});
    Settings egypt{30.06263,31.24967,Egyptian,false};
    auto times=schedule(day,120,egypt);
    auto today=times.today;
    expect(today.available&&!today.adjusted,"Cairo schedule");
    // Egyptian convention, 12 Dec 2026. Allow a minute for different city centers and rounding.
    // https://onlinehijri.com/en/prayer-times/cairo/monthly
    int reference[]={309,710,877,1016,1099};
    for(int i=0;i<Count;++i) {
        int minutes=static_cast<int>((today.utc[i]-midnight(day))/60)+120;
        expect(std::abs(minutes-reference[i])<=1,"Cairo reference time");
        expect(times.next(today.utc[i]-1).index==i,"One second before a prayer");
        expect(times.next(today.utc[i]).index==(i+1)%Count,"At a prayer boundary");
    }
    expect(times.next(today.utc[Isha]).utc==times.tomorrow.utc[Fajr],"Tomorrow's actual Fajr");
    expect(times.next(midnight(day)-7200).utc==today.utc[Fajr],"Fajr at local midnight");
    egypt.hanafi=true;
    expect(calculate(day,120,egypt).utc[Asr]>today.utc[Asr],"Hanafi Asr");
    egypt.method=WorldLeague;
    expect(calculate(day,120,egypt).utc[Fajr]>today.utc[Fajr],"Different dawn angle");
    Settings makkah{21.427,39.826,UmmAlQura,false};
    for(int evening:{16,17}) {
        auto sa=calculate(gregorianDay({2026,2,evening}),180,makkah);
        expect(sa.available&&sa.utc[Isha]-sa.utc[Maghrib]==(evening==17?120:90)*60,"Ramadan starts at sunset");
    }
    int june=gregorianDay({2026,6,21});
    auto london=calculate(june,60,{51.51,-.13,WorldLeague,false});
    expect(london.available&&london.adjusted,"High latitude twilight rule");
    expect(!calculate(june,120,{69.65,18.96,WorldLeague,false}).available,"Polar day has no sunset");
    auto late=schedule(june,180,{60.17,24.94,WorldLeague,false});
    auto now=midnight(june)-3*3600;
    expect(late.previous.available&&late.previous.utc[Isha]>now&&late.next(now).utc==late.previous.utc[Isha],
           "Yesterday's Isha after midnight");
    auto apia=calculate(june,780,{-13.83,-171.75,WorldLeague,false});
    expect(apia.available&&std::abs(apia.utc[Dhuhr]-midnight(june)+3600)<3600,"West of the date line");
}
void locations() {
    expect(findCities(L"   ").empty()&&findCities(L"Nowhere-12345").empty(),"Empty and missing cities");
    expect(findCities(L"a").size()==40,"Bounded city search");
    expect(findCities(L"Obour").at(0).country=="EG","Obour spelling");
    expect(findCities(L"Medina").at(0).country=="SA","Alternate city spelling");
    auto cairo=findCities(L"  cAiRo  ").at(0);
    expect(cairo.name==L"Cairo, Egypt"&&cairo.zone==L"Egypt Standard Time","Cairo search");
    expect(Preference{cairo}.settings().method==Egyptian,"Egyptian default");
    auto london=findCities(L"London");
    expect(london.size()>=2&&london[0].country=="GB"&&london[1].country=="CA","Disambiguate cities");
    CityClock zone;
    zone.select(london[0].zone);
    auto spring=midnight(gregorianDay({2026,3,29}));
    expect(zone.local(spring+3599).wHour==0&&zone.local(spring+3600).wHour==2,"London spring transition");
    zone.select(cairo.zone);
    expect(zone.local(midnight(gregorianDay({2026,12,12}))-1).wHour==1,"Cairo time independent of computer");
    zone.select(findCities(L"New York City").at(0).zone);
    expect(zone.local(spring).wDay==28,"New York local date");
    zone.select(findCities(L"Kathmandu").at(0).zone);
    expect(zone.local(spring).wHour==5&&zone.local(spring).wMinute==45,"Fractional offset");
    wchar_t path[MAX_PATH]{},file[MAX_PATH]{};
    expect(GetTempPathW(MAX_PATH,path)&&GetTempFileNameW(path,L"tdp",0,file),"Temporary settings file");
    expect(!loadPreference(file).city.id,"First run asks for a city");
    savePreference(file,{cairo,Karachi,true});
    auto saved=loadPreference(file);
    expect(saved.city.id==cairo.id&&saved.method==Karachi&&saved.hanafi,"Restored location and method");
    savePreference(file,{});
    expect(!loadPreference(file).city.id,"Forget location");
    WritePrivateProfileStringW(L"Prayer",L"Location",L"360630 500 1",file);
    expect(!loadPreference(file).city.id,"Corrupt settings discarded");
    DeleteFileW(file);
}
int main() {
    try {
        calculations();locations();
        std::cout<<"PASS: Prayer calculations, next prayer, city search, time zones and saved settings.\n";
    } catch(const std::exception& e) {
        std::cerr<<"FAIL: "<<e.what()<<"\n";
        return 1;
    }
}
