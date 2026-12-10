#include "../src/domain/ntp_time.h"
#include "../src/platform/google_time.h"
#include "../src/platform/task_time.h"
#include <iostream>
#include <functional>
#include <cstring>
using namespace dayapp;
int checks=0;
void expect(bool condition,const char* message){++checks;if(!condition)throw std::runtime_error(message);}
void rejects(const std::function<void()>& action,const char* message){bool rejected=false;try{action();}catch(const std::exception&){rejected=true;}expect(rejected,message);}
void stamp(NtpPacket& packet,int offset,std::int64_t utc) {
    std::uint64_t seconds=static_cast<std::uint64_t>(utc/1000+2208988800LL),fraction=(static_cast<std::uint64_t>(utc%1000)<<32)/1000;
    for(int i=3;i>=0;--i){packet[offset+i]=static_cast<unsigned char>(seconds);seconds>>=8;packet[offset+4+i]=static_cast<unsigned char>(fraction);fraction>>=8;}
}
int main(int argc,char** argv){try {
    if(argc>1&&!std::strcmp(argv[1],"--live")) {
        GoogleClock clock;clock.sync(true);
        for(int i=0;i<600;++i){auto reading=clock.read();if(reading.synchronized){std::wcout<<L"Google UTC seconds: "<<reading.utcMilliseconds/1000<<L"; local: "<<formattedTaskTime(reading.utcMilliseconds/1000)<<L"; "<<utcOffsetText(utcOffsetMinutes(localTaskTime(reading.utcMilliseconds/1000),reading.utcMilliseconds/1000))<<(reading.httpsFallback?L"; source=Google HTTPS":L"; source=Google NTP")<<L'\n';return 0;}if(!reading.syncing){std::wcerr<<reading.error<<L'\n';return 1;}Sleep(50);}
        std::cerr<<"Google time synchronization timed out.\n";return 1;
    }
    NtpPacket request{},response{};request[0]=0x23;for(int i=40;i<48;++i)request[i]=static_cast<unsigned char>(i);
    response[0]=0x24;response[1]=1;std::copy(request.begin()+40,request.end(),response.begin()+24);
    std::int64_t base=1796925600000LL;stamp(response,32,base);stamp(response,40,base+10);
    auto sample=ntpSample(request,response,100);expect(sample>=base+53&&sample<=base+55,"Google sample compensates return-path network latency");
    auto invalid=response;invalid[24]^=1;rejects([&]{ntpSample(request,invalid,100);},"Unrelated reply rejected");
    invalid=response;invalid[0]=0xE4;rejects([&]{ntpSample(request,invalid,100);},"Unsynchronized server rejected");
    invalid=response;invalid[1]=0;rejects([&]{ntpSample(request,invalid,100);},"Rate-limited server rejected");
    invalid=response;invalid[0]=0x23;rejects([&]{ntpSample(request,invalid,100);},"Client-mode response rejected");
    invalid=response;invalid[1]=16;rejects([&]{ntpSample(request,invalid,100);},"Invalid stratum rejected");
    invalid=response;stamp(invalid,40,base-100);rejects([&]{ntpSample(request,invalid,100);},"Reversed server timestamps rejected");
    rejects([&]{ntpSample(request,response,5000);},"Slow samples rejected");
    invalid=response;stamp(invalid,40,base+1000);rejects([&]{ntpSample(request,invalid,100);},"Impossible processing delay rejected");
    invalid=response;std::fill(invalid.begin()+40,invalid.end(),0);rejects([&]{ntpSample(request,invalid,100);},"Empty timestamp rejected");
    stamp(response,32,2208988800000LL);stamp(response,40,2208988800000LL);expect(ntpSample(request,response,0)==2208988800000LL,"NTP era rollover after 2036");
    NetworkTimeAnchor clock;expect(!clock.available(),"No sample before synchronization");clock.set(base,1000);expect(clock.now(2500)==base+1500,"Synchronized time advances independently of system wall-clock changes");expect(clock.now(3601000)==base+3600000,"Synchronized time includes elapsed sleep");expect(clock.age(2500)==1500,"Last sync age uses elapsed time");
    expect(utcOffsetText(120)==L"UTC+02:00"&&utcOffsetText(180)==L"UTC+03:00"&&utcOffsetText(-210)==L"UTC-03:30","Explicit time-zone display");
    SYSTEMTIME local{};local.wYear=2026;local.wMonth=12;local.wDay=11;local.wHour=1;
    SYSTEMTIME utc=local;utc.wDay=10;utc.wHour=23;FILETIME file{};SystemTimeToFileTime(&utc,&file);ULARGE_INTEGER ticks{};ticks.LowPart=file.dwLowDateTime;ticks.HighPart=file.dwHighDateTime;
    auto seconds=static_cast<std::int64_t>(ticks.QuadPart/10000000ULL)-11644473600LL;expect(utcOffsetMinutes(local,seconds)==120,"UTC offset handles local date rollover");
    std::cout<<"PASS: "<<checks<<" Google clock checks (fake packets; no network).\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
