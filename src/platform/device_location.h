#pragma once
#include "windows_util.h"
#include <objbase.h>
#include <shellapi.h>

namespace dayapp {
// Minimal Windows Location API declarations: the MinGW.org toolchain ships no locationapi.h.
// This is the API behind .NET's GeoCoordinateWatcher and still serves desktop apps on Windows 10/11.
namespace location_api {
enum ReportStatus { NotSupported=0, Error=1, AccessDenied=2, Initializing=3, Running=4 };
struct ILocationReport : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetSensorID(GUID* sensor)=0;
    virtual HRESULT STDMETHODCALLTYPE GetTimestamp(SYSTEMTIME* time)=0;
    virtual HRESULT STDMETHODCALLTYPE GetValue(const void* key,void* value)=0;
};
struct ILatLongReport : ILocationReport {
    virtual HRESULT STDMETHODCALLTYPE GetLatitude(double* value)=0;
    virtual HRESULT STDMETHODCALLTYPE GetLongitude(double* value)=0;
    virtual HRESULT STDMETHODCALLTYPE GetErrorRadius(double* meters)=0;
    virtual HRESULT STDMETHODCALLTYPE GetAltitude(double* value)=0;
    virtual HRESULT STDMETHODCALLTYPE GetAltitudeError(double* value)=0;
};
struct ILocationEvents : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE OnLocationChanged(REFIID type,ILocationReport* report)=0;
    virtual HRESULT STDMETHODCALLTYPE OnStatusChanged(REFIID type,int status)=0;
};
struct ILocation : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE RegisterForReport(ILocationEvents* events,REFIID type,DWORD interval)=0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterForReport(REFIID type)=0;
    virtual HRESULT STDMETHODCALLTYPE GetReport(REFIID type,ILocationReport** report)=0;
    virtual HRESULT STDMETHODCALLTYPE GetReportStatus(REFIID type,int* status)=0;
    virtual HRESULT STDMETHODCALLTYPE GetReportInterval(REFIID type,DWORD* interval)=0;
    virtual HRESULT STDMETHODCALLTYPE SetReportInterval(REFIID type,DWORD interval)=0;
    virtual HRESULT STDMETHODCALLTYPE GetDesiredAccuracy(REFIID type,int* accuracy)=0;
    virtual HRESULT STDMETHODCALLTYPE SetDesiredAccuracy(REFIID type,int accuracy)=0;
    virtual HRESULT STDMETHODCALLTYPE RequestPermissions(HWND parent,IID* types,ULONG count,BOOL modal)=0;
};
const GUID clsidLocation={0xE5B8E079,0xEE6D,0x4E33,{0xA4,0x38,0xC8,0x7F,0x2E,0x95,0x92,0x54}};
const GUID iidLocation={0xAB2ECE69,0x56D9,0x4F28,{0xB5,0x25,0xDE,0x1B,0x0E,0xE4,0x42,0x37}};
const GUID iidLocationEvents={0xCAE02BBF,0x798B,0x4508,{0xA2,0x07,0x35,0xA7,0x90,0x6D,0xC7,0x3D}};
const GUID iidLatLongReport={0x7FED806D,0x0EF8,0x4F07,{0x80,0xAC,0x36,0xA0,0xBE,0xAE,0x31,0x34}};
}

struct Coordinates {
    double latitude=0,longitude=0,accuracyMeters=0;
};
// Windows Settings > Privacy > Location, read from the capability consent store.
enum class LocationAccess { Allowed, DeviceOff, AppsOff, DesktopAppsOff };
enum class LocationResult { Waiting, Found, Denied, Unavailable };

// Pure mapping so tests can cover every combination of the three switches.
inline LocationAccess locationAccessFrom(bool deviceAllowed,bool appsAllowed,bool desktopAppsAllowed) {
    if(!deviceAllowed)return LocationAccess::DeviceOff;
    if(!appsAllowed)return LocationAccess::AppsOff;
    if(!desktopAppsAllowed)return LocationAccess::DesktopAppsOff;
    return LocationAccess::Allowed;
}
inline bool consentAllows(HKEY root,const wchar_t* path) {
    wchar_t value[16]{};DWORD bytes=sizeof(value)-sizeof(wchar_t),type=0;HKEY key=nullptr;
    // Tandone is 32-bit: without the 64-bit view, HKLM reads land in WOW6432Node and miss the device switch.
    constexpr REGSAM view64=0x0100; // KEY_WOW64_64KEY, ignored on 32-bit Windows.
    if(RegOpenKeyExW(root,path,0,KEY_QUERY_VALUE|view64,&key)!=ERROR_SUCCESS)return true; // Older Windows: no switch.
    LONG status=RegQueryValueExW(key,L"Value",nullptr,&type,reinterpret_cast<BYTE*>(value),&bytes);
    RegCloseKey(key);
    return status!=ERROR_SUCCESS||type!=REG_SZ||lstrcmpiW(value,L"Deny")!=0;
}
inline LocationAccess locationAccess() {
    const wchar_t* store=L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\location";
    const wchar_t* desktop=L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\location\\NonPackaged";
    return locationAccessFrom(consentAllows(HKEY_LOCAL_MACHINE,store),consentAllows(HKEY_CURRENT_USER,store),
                              consentAllows(HKEY_CURRENT_USER,desktop));
}
inline std::wstring locationProblem(LocationAccess access) {
    switch(access) {
    case LocationAccess::DeviceOff:
        return L"Location is turned off in Windows. Turn it on in Windows Settings > Privacy > Location.";
    case LocationAccess::AppsOff:
        return L"Windows does not let apps use your location. Turn on \"Allow apps to access your location\" in Windows Settings > Privacy > Location.";
    case LocationAccess::DesktopAppsOff:
        return L"Windows does not let desktop apps use your location. Turn on \"Allow desktop apps to access your location\" in Windows Settings > Privacy > Location.";
    default:
        return L"";
    }
}
inline std::wstring locationProblem(LocationResult result) {
    if(result==LocationResult::Denied)return locationProblem(LocationAccess::DesktopAppsOff);
    return L"Windows could not find your location. Connecting to Wi-Fi usually helps, or choose your city instead.";
}

// One location request, polled from the UI thread's existing one-second timer so nothing blocks.
// The report events are not used; registering only keeps the Windows location provider running.
class DeviceLocation {
    struct Events : location_api::ILocationEvents {
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** result) override {
            if(!result)return E_POINTER;
            if(IsEqualGUID(id,IID_IUnknown)||IsEqualGUID(id,location_api::iidLocationEvents)){*result=this;return S_OK;}
            *result=nullptr;return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override {return 2;}
        ULONG STDMETHODCALLTYPE Release() override {return 1;}
        HRESULT STDMETHODCALLTYPE OnLocationChanged(REFIID,location_api::ILocationReport*) override {return S_OK;}
        HRESULT STDMETHODCALLTYPE OnStatusChanged(REFIID,int) override {return S_OK;}
    } events;
    location_api::ILocation* location=nullptr;
    bool registered=false,uninitialize=false;
public:
    DeviceLocation() {
        HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        uninitialize=SUCCEEDED(com);
        if(FAILED(com)&&com!=RPC_E_CHANGED_MODE)return;
        if(FAILED(CoCreateInstance(location_api::clsidLocation,nullptr,CLSCTX_INPROC_SERVER,location_api::iidLocation,
                                   reinterpret_cast<void**>(&location)))){location=nullptr;return;}
        registered=SUCCEEDED(location->RegisterForReport(&events,location_api::iidLatLongReport,0));
    }
    DeviceLocation(const DeviceLocation&)=delete;
    DeviceLocation& operator=(const DeviceLocation&)=delete;
    ~DeviceLocation() {
        if(location) {
            if(registered)location->UnregisterForReport(location_api::iidLatLongReport);
            location->Release();
        }
        if(uninitialize)CoUninitialize();
    }
    LocationResult poll(Coordinates& result) {
        if(!location)return LocationResult::Unavailable;
        int status=location_api::Initializing;
        if(FAILED(location->GetReportStatus(location_api::iidLatLongReport,&status)))return LocationResult::Waiting;
        if(status==location_api::AccessDenied)return LocationResult::Denied;
        if(status==location_api::NotSupported)return LocationResult::Unavailable;
        // Error and Initializing can both clear once a Wi-Fi scan completes; the caller applies a timeout.
        if(status!=location_api::Running)return LocationResult::Waiting;
        location_api::ILocationReport* report=nullptr;
        location_api::ILatLongReport* position=nullptr;
        bool found=false;
        if(SUCCEEDED(location->GetReport(location_api::iidLatLongReport,&report))&&report&&
           SUCCEEDED(report->QueryInterface(location_api::iidLatLongReport,reinterpret_cast<void**>(&position)))&&position) {
            Coordinates value;
            found=SUCCEEDED(position->GetLatitude(&value.latitude))&&SUCCEEDED(position->GetLongitude(&value.longitude))&&
                  value.latitude>=-90&&value.latitude<=90&&value.longitude>=-180&&value.longitude<=180;
            if(FAILED(position->GetErrorRadius(&value.accuracyMeters)))value.accuracyMeters=0;
            if(found)result=value;
        }
        if(position)position->Release();
        if(report)report->Release();
        return found?LocationResult::Found:LocationResult::Waiting;
    }
};

inline bool openLocationSettings() {
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",L"ms-settings:privacy-location",nullptr,nullptr,SW_SHOWNORMAL))>32;
}
}
