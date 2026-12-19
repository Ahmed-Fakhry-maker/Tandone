#pragma once
#include "windows_util.h"
#include <objbase.h>
#include <vector>

namespace dayapp {
// Minimal Windows Core Audio declarations: the MinGW.org toolchain ships no audiopolicy.h.
namespace core_audio {
struct IMMDevice;
struct IMMDeviceCollection : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCount(UINT* count)=0;
    virtual HRESULT STDMETHODCALLTYPE Item(UINT index,IMMDevice** device)=0;
};
struct IMMDeviceEnumerator : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE EnumAudioEndpoints(int flow,DWORD state,IMMDeviceCollection** devices)=0;
    virtual HRESULT STDMETHODCALLTYPE GetDefaultAudioEndpoint(int flow,int role,IMMDevice** device)=0;
    virtual HRESULT STDMETHODCALLTYPE GetDevice(LPCWSTR id,IMMDevice** device)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterEndpointNotificationCallback(void* client)=0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterEndpointNotificationCallback(void* client)=0;
};
struct IMMDevice : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Activate(REFIID id,DWORD context,void* parameters,void** result)=0;
    virtual HRESULT STDMETHODCALLTYPE OpenPropertyStore(DWORD access,void** properties)=0;
    virtual HRESULT STDMETHODCALLTYPE GetId(LPWSTR* id)=0;
    virtual HRESULT STDMETHODCALLTYPE GetState(DWORD* state)=0;
};
struct IAudioSessionControl : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetState(int* state)=0;
    virtual HRESULT STDMETHODCALLTYPE GetDisplayName(LPWSTR* name)=0;
    virtual HRESULT STDMETHODCALLTYPE SetDisplayName(LPCWSTR name,const GUID* context)=0;
    virtual HRESULT STDMETHODCALLTYPE GetIconPath(LPWSTR* path)=0;
    virtual HRESULT STDMETHODCALLTYPE SetIconPath(LPCWSTR path,const GUID* context)=0;
    virtual HRESULT STDMETHODCALLTYPE GetGroupingParam(GUID* group)=0;
    virtual HRESULT STDMETHODCALLTYPE SetGroupingParam(const GUID* group,const GUID* context)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterAudioSessionNotification(void* client)=0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterAudioSessionNotification(void* client)=0;
};
struct IAudioSessionControl2 : IAudioSessionControl {
    virtual HRESULT STDMETHODCALLTYPE GetSessionIdentifier(LPWSTR* id)=0;
    virtual HRESULT STDMETHODCALLTYPE GetSessionInstanceIdentifier(LPWSTR* id)=0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessId(DWORD* process)=0;
    virtual HRESULT STDMETHODCALLTYPE IsSystemSoundsSession()=0;
    virtual HRESULT STDMETHODCALLTYPE SetDuckingPreference(BOOL optOut)=0;
};
struct IAudioSessionEnumerator : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetCount(int* count)=0;
    virtual HRESULT STDMETHODCALLTYPE GetSession(int index,IAudioSessionControl** session)=0;
};
struct IAudioSessionManager2 : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetAudioSessionControl(const GUID* session,DWORD flags,IAudioSessionControl** control)=0;
    virtual HRESULT STDMETHODCALLTYPE GetSimpleAudioVolume(const GUID* session,DWORD flags,void** volume)=0;
    virtual HRESULT STDMETHODCALLTYPE GetSessionEnumerator(IAudioSessionEnumerator** sessions)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterSessionNotification(void* client)=0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterSessionNotification(void* client)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterDuckNotification(LPCWSTR session,void* client)=0;
    virtual HRESULT STDMETHODCALLTYPE UnregisterDuckNotification(void* client)=0;
};
struct ISimpleAudioVolume : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetMasterVolume(float level,const GUID* context)=0;
    virtual HRESULT STDMETHODCALLTYPE GetMasterVolume(float* level)=0;
    virtual HRESULT STDMETHODCALLTYPE SetMute(BOOL mute,const GUID* context)=0;
    virtual HRESULT STDMETHODCALLTYPE GetMute(BOOL* mute)=0;
};
struct IAudioMeterInformation : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float* peak)=0;
};
const GUID mmDeviceEnumerator={0xBCDE0395,0xE52F,0x467C,{0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E}};
const GUID iidDeviceEnumerator={0xA95664D2,0x9614,0x4F35,{0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6}};
const GUID iidSessionManager2={0x77AA99A0,0x1BD6,0x484F,{0x8B,0xC7,0x2C,0x65,0x4C,0x9A,0x9B,0x6F}};
const GUID iidSessionControl2={0xBFB7FF88,0x7239,0x4FC9,{0x8F,0xA2,0x07,0xC9,0x50,0xBE,0x9C,0x6D}};
const GUID iidSimpleVolume={0x87CE5498,0x68D6,0x44E5,{0x92,0x15,0x6D,0xA4,0x7E,0xF8,0x83,0xD8}};
const GUID iidMeter={0xC02216F6,0x8C67,0x4B5B,{0x9D,0x00,0xD0,0x08,0xE7,0x3E,0x00,0x64}};
template<class T> struct Ref {
    T* p=nullptr;
    Ref()=default;
    Ref(const Ref&)=delete;
    Ref& operator=(const Ref&)=delete;
    ~Ref(){if(p)p->Release();}
    T** out(){if(p){p->Release();p=nullptr;}return &p;}
    void** raw(){return reinterpret_cast<void**>(out());}
    T* operator->()const{return p;}
};
}

// Silences other apps while the Adhan plays: playing media is paused through the system
// Play/Pause key, and every other app's audio session is muted until this object ends.
// Media stays paused afterwards; only the mute state each app had is restored.
class MediaPause {
    std::vector<core_audio::ISimpleAudioVolume*> muted;
    bool uninitialize=false;
    static void pressPlayPause() {
        INPUT keys[2]{};
        for(auto& key:keys){key.type=INPUT_KEYBOARD;key.ki.wVk=VK_MEDIA_PLAY_PAUSE;key.ki.dwFlags=KEYEVENTF_EXTENDEDKEY;}
        keys[1].ki.dwFlags|=KEYEVENTF_KEYUP;
        SendInput(2,keys,sizeof(INPUT));
    }
    template<class Visit> static void sessions(Visit visit) {
        using namespace core_audio;
        Ref<IMMDeviceEnumerator> devices;
        if(FAILED(CoCreateInstance(mmDeviceEnumerator,nullptr,CLSCTX_ALL,iidDeviceEnumerator,devices.raw())))return;
        Ref<IMMDeviceCollection> outputs;
        if(FAILED(devices->EnumAudioEndpoints(0/*eRender*/,1/*DEVICE_STATE_ACTIVE*/,outputs.out())))return;
        UINT count=0;outputs->GetCount(&count);
        for(UINT i=0;i<count;++i) {
            Ref<IMMDevice> device;Ref<IAudioSessionManager2> manager;Ref<IAudioSessionEnumerator> list;
            if(FAILED(outputs->Item(i,device.out()))||
               FAILED(device->Activate(iidSessionManager2,CLSCTX_ALL,nullptr,manager.raw()))||
               FAILED(manager->GetSessionEnumerator(list.out())))continue;
            int total=0;list->GetCount(&total);
            for(int s=0;s<total;++s) {
                Ref<IAudioSessionControl> session;Ref<IAudioSessionControl2> details;DWORD process=0;
                if(FAILED(list->GetSession(s,session.out()))||
                   FAILED(session->QueryInterface(iidSessionControl2,details.raw())))continue;
                // Leave Tandone's own Adhan and Windows system sounds audible.
                if(details->IsSystemSoundsSession()==S_OK||FAILED(details->GetProcessId(&process))||
                   process==GetCurrentProcessId())continue;
                visit(session.p);
            }
        }
    }
    static bool audible() {
        bool heard=false;
        for(int sample=0;sample<5&&!heard;++sample) {
            if(sample)Sleep(30);
            sessions([&](core_audio::IAudioSessionControl* session) {
                int state=0;float peak=0;core_audio::Ref<core_audio::IAudioMeterInformation> meter;
                if(SUCCEEDED(session->GetState(&state))&&state==1/*AudioSessionStateActive*/&&
                   SUCCEEDED(session->QueryInterface(core_audio::iidMeter,meter.raw()))&&
                   SUCCEEDED(meter->GetPeakValue(&peak))&&peak>0.0001f)heard=true;
            });
        }
        return heard;
    }
public:
    MediaPause() {
        HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        uninitialize=SUCCEEDED(com);
        if(FAILED(com)&&com!=RPC_E_CHANGED_MODE)return;
        // Only press Play/Pause while something is audible, so paused media is never resumed.
        if(audible())pressPlayPause();
        sessions([&](core_audio::IAudioSessionControl* session) {
            core_audio::ISimpleAudioVolume* volume=nullptr;BOOL mute=FALSE;
            if(FAILED(session->QueryInterface(core_audio::iidSimpleVolume,reinterpret_cast<void**>(&volume)))||!volume)return;
            if(SUCCEEDED(volume->GetMute(&mute))&&!mute&&SUCCEEDED(volume->SetMute(TRUE,nullptr)))muted.push_back(volume);
            else volume->Release();
        });
    }
    MediaPause(const MediaPause&)=delete;
    MediaPause& operator=(const MediaPause&)=delete;
    ~MediaPause() {
        for(auto volume:muted){volume->SetMute(FALSE,nullptr);volume->Release();}
        if(uninitialize)CoUninitialize();
    }
};
}
