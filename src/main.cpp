#include "platform/windows_util.h"
#include "platform/google_time.h"
#include "infrastructure/sqlite_repository.h"
#include "infrastructure/google_calendar_gateway.h"
#include "presentation/window.h"
#include "presentation/message_dialog.h"
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <memory>

namespace {
std::wstring dataDirectory() {
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv)throw std::runtime_error("Could not read startup options.");
    std::wstring directory;
    for(int i=1;i<argc;++i){
        if(std::wstring(argv[i])==L"--data-dir"&&i+1<argc)directory=argv[++i];
        else {LocalFree(argv);throw std::runtime_error("Usage: Tandone.exe [--data-dir <existing-parent-folder/new-folder>]");}
    }
    LocalFree(argv);
    if(directory.empty()) {
        wchar_t executable[32768]{};
        DWORD length=GetModuleFileNameW(nullptr,executable,32768);
        if(length&&length<32768) {
            std::wstring folder(executable);folder=folder.substr(0,folder.find_last_of(L"\\/"));
            DWORD marker=GetFileAttributesW((folder+L"\\tandone.portable").c_str());
            DWORD legacyMarker=GetFileAttributesW((folder+L"\\daylight.portable").c_str());
            if((marker!=INVALID_FILE_ATTRIBUTES&&!(marker&FILE_ATTRIBUTE_DIRECTORY))||
               (legacyMarker!=INVALID_FILE_ATTRIBUTES&&!(legacyMarker&FILE_ATTRIBUTE_DIRECTORY)))directory=folder+L"\\data";
        }
    }
    if(directory.empty()) {
        wchar_t path[MAX_PATH]{};
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,path)))
            throw std::runtime_error("Could not find your local application data folder.");
        // Stable storage identity: rebranding must not strand existing tasks.
        directory=std::wstring(path)+L"\\Daylight";
    }
    wchar_t absolute[32768]{};
    DWORD size=GetFullPathNameW(directory.c_str(),32768,absolute,nullptr);
    if(!size||size>=32768)throw std::runtime_error("The data folder path is too long.");
    directory=absolute;dayapp::ensureDirectory(directory);return directory;
}
struct MutexHandle {
    HANDLE handle=nullptr;
    ~MutexHandle(){if(handle)CloseHandle(handle);}
};
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR arguments,int showCommand) {
    // The one-shot elevated operation never opens the task database or starts the UI.
    if(std::string(arguments)=="--sync-windows-clock") {
        try {return static_cast<int>(dayapp::runClockHelper());}
        catch(...) {return ERROR_GEN_FAILURE;}
    }
    // Manifest provides DPI awareness; dynamic calls are unnecessary on older SDKs.
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_STANDARD_CLASSES|ICC_DATE_CLASSES};InitCommonControlsEx(&controls);
    Gdiplus::GdiplusStartupInput startup;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&startup,nullptr)!=Gdiplus::Ok){MessageBoxW(nullptr,L"Could not start Windows graphics.",L"Tandone",MB_OK|MB_ICONERROR);return 1;}
    int result=0;
    try {
        std::wstring directory=dataDirectory();
        // One writer UI per data folder. Distinct --data-dir instances remain
        // independent, which also isolates tests from the user's real tasks.
        std::wstring canonical=directory;
        for(auto& c:canonical)c=static_cast<wchar_t>(std::towlower(c));
        unsigned long long hash=1469598103934665603ULL;
        for(wchar_t c:canonical){hash^=c;hash*=1099511628211ULL;}
        MutexHandle mutex;
        std::wstring name=L"Local\\Daylight.Data."+dayapp::number(hash);
        mutex.handle=CreateMutexW(nullptr,FALSE,name.c_str());
        if(!mutex.handle)throw std::runtime_error("Could not protect your task database from duplicate instances.");
        if(GetLastError()==ERROR_ALREADY_EXISTS){dayapp::ui::showMessage(nullptr,L"Tandone is already open",L"Your tasks are already open",L"Tandone is already open for this data folder. Switch to the existing window.");}
        else {
            dayapp::SqliteRepository repository(directory+L"\\tasks.db");
            dayapp::MainWindow application(repository,repository,directory,std::unique_ptr<dayapp::CalendarGateway>(new dayapp::GoogleCalendarGateway));
            HWND window=application.create(instance,showCommand);
            MSG message{};BOOL next;
            while((next=GetMessageW(&message,nullptr,0,0))>0){
                if(application.translate(message))continue;
                if(!IsDialogMessageW(window,&message)){TranslateMessage(&message);DispatchMessageW(&message);}
            }
            if(next==-1)result=1;
        }
    } catch(const std::exception& error){
        dayapp::ui::showMessage(nullptr,L"Tandone could not start",L"Could not open your tasks",dayapp::fromUtf8(error.what()),true);result=1;
    }
    Gdiplus::GdiplusShutdown(token);return result;
}
