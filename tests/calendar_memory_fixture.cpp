// Development-only fixture; never linked into or packaged with the real app.
// Runs the real UI/queue/worker/WinHTTP stack using a public unauthenticated
// UserInfo probe. Sends no task content and creates no Google events.
#include "../src/presentation/window.h"
#include "../src/infrastructure/sqlite_repository.h"
#include "../src/platform/google_http.h"
#include <gdiplus.h>

namespace {
class ProbeGateway final:public dayapp::CalendarGateway {
    dayapp::GoogleHttp http;
    bool probed=false;
    std::wstring probeMessage;
public:
    dayapp::CalendarConnection authorize(const dayapp::CalendarConfig&,const dayapp::CalendarConnection& existing)override{return existing;}
    bool hasCredentials(const dayapp::CalendarConfig&,const dayapp::CalendarConnection&)override{return true;}
    dayapp::CalendarResult synchronize(const dayapp::CalendarConfig&,const dayapp::CalendarWork&,std::int64_t)override {
        if(!probed) {
            try {
                auto r=http.request(L"openidconnect.googleapis.com",L"/v1/userinfo",L"GET");
                probeMessage=L"Read-only TLS probe HTTP "+dayapp::number(r.status)+L"; no task data sent";
            } catch(...) {probeMessage=L"Read-only TLS probe could not reach Google; no task data sent";}
            probed=true;
        }
        return {dayapp::CalendarResult::Kind::Retry,{},probeMessage,20};
    }
    void disconnect(const dayapp::CalendarConfig&,const dayapp::CalendarConnection&)override{}
    void cancel()override{http.cancel();}
    void reset()override{http.reset();}
};
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int show) {
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES|ICC_DATE_CLASSES};InitCommonControlsEx(&controls);
    Gdiplus::GdiplusStartupInput input;ULONG_PTR graphics=0;
    if(Gdiplus::GdiplusStartup(&graphics,&input,nullptr)!=Gdiplus::Ok)return 1;
    int result=0;
    try {
        wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,32768);std::wstring folder=executable;folder=folder.substr(0,folder.find_last_of(L"\\/"));
        dayapp::SqliteRepository repository(folder+L"\\data\\tasks.db");
        repository.setCalendarClient(L"memory-fixture.apps.googleusercontent.com",L"");
        dayapp::CalendarConnection c;c.subject=L"memory-fixture";c.email=L"fixture@example.invalid";c.calendarId=L"fixture@example.invalid";
        repository.connectCalendar(c);repository.enableCalendar(true);
        dayapp::MainWindow app(repository,repository,folder+L"\\data",std::unique_ptr<dayapp::CalendarGateway>(new ProbeGateway));
        HWND window=app.create(instance,show);SetWindowTextW(window,L"Tandone Calendar memory fixture");
        MSG message{};BOOL next;
        while((next=GetMessageW(&message,nullptr,0,0))>0){if(!app.translate(message)){TranslateMessage(&message);DispatchMessageW(&message);}}
        if(next==-1)result=1;
    }catch(...){result=1;}
    Gdiplus::GdiplusShutdown(graphics);return result;
}
