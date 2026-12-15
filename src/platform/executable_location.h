#pragma once
#include "windows_util.h"

namespace dayapp {
// Windows keeps reporting the load-time path after a running program's folder is
// renamed or moved. The file ID survives a move within the volume, so remember it
// at startup. Keeping a handle open instead would block renaming the folder.
class ExecutableLocation {
    std::wstring original;
    BY_HANDLE_FILE_INFORMATION identity{};
    bool identified=false;
    static constexpr DWORD shareAll=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
    struct File {
        HANDLE value=INVALID_HANDLE_VALUE;
        explicit File(HANDLE value):value(value){}
        File(const File&)=delete;
        File& operator=(const File&)=delete;
        ~File(){if(valid())CloseHandle(value);}
        bool valid()const{return value!=INVALID_HANDLE_VALUE;}
    };
    // Matches FILE_ID_DESCRIPTOR, which older MinGW headers do not declare.
    struct FileId {
        DWORD size;
        int type;
        union {LARGE_INTEGER file;BYTE extended[16];};
    };
    bool sameFile(HANDLE file)const {
        BY_HANDLE_FILE_INFORMATION found{};
        return GetFileInformationByHandle(file,&found)&&found.dwVolumeSerialNumber==identity.dwVolumeSerialNumber&&
            found.nFileIndexHigh==identity.nFileIndexHigh&&found.nFileIndexLow==identity.nFileIndexLow&&
            found.nFileSizeHigh==identity.nFileSizeHigh&&found.nFileSizeLow==identity.nFileSizeLow&&
            CompareFileTime(&found.ftCreationTime,&identity.ftCreationTime)==0;
    }
    std::wstring findMoved()const {
        using OpenById=HANDLE (WINAPI*)(HANDLE,FileId*,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD);
        using FinalPath=DWORD (WINAPI*)(HANDLE,LPWSTR,DWORD,DWORD);
        HMODULE kernel=GetModuleHandleW(L"kernel32.dll");
        auto openById=reinterpret_cast<OpenById>(GetProcAddress(kernel,"OpenFileById"));
        auto finalPath=reinterpret_cast<FinalPath>(GetProcAddress(kernel,"GetFinalPathNameByHandleW"));
        std::wstring root(original.size()+MAX_PATH,L'\0');
        if(!identified||!openById||!finalPath||!GetVolumePathNameW(original.c_str(),&root[0],static_cast<DWORD>(root.size())))return {};
        File volume(CreateFileW(root.c_str(),0,shareAll,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr));
        if(!volume.valid())return {};
        FileId id{};id.size=sizeof(id);
        id.file.LowPart=identity.nFileIndexLow;id.file.HighPart=static_cast<LONG>(identity.nFileIndexHigh);
        File file(openById(volume.value,&id,0,shareAll,nullptr,0));
        if(!file.valid()||!sameFile(file.value))return {};
        std::wstring path(32768,L'\0');
        DWORD length=finalPath(file.value,&path[0],static_cast<DWORD>(path.size()),0);
        if(!length||length>=path.size())return {};
        path.resize(length);
        if(path.compare(0,8,L"\\\\?\\UNC\\")==0)return L"\\\\"+path.substr(8);
        return path.compare(0,4,L"\\\\?\\")==0?path.substr(4):path;
    }
public:
    explicit ExecutableLocation(const std::wstring& path):original(path) {
        File file(CreateFileW(path.c_str(),0,shareAll,nullptr,OPEN_EXISTING,0,nullptr));
        identified=file.valid()&&GetFileInformationByHandle(file.value,&identity);
    }
    // Empty when the executable was deleted or moved to another drive.
    std::wstring current()const {
        DWORD attributes=original.empty()?INVALID_FILE_ATTRIBUTES:GetFileAttributesW(original.c_str());
        if(attributes!=INVALID_FILE_ATTRIBUTES&&!(attributes&FILE_ATTRIBUTE_DIRECTORY))return original;
        return findMoved();
    }
};

// First call must happen at startup, before the folder can move.
inline const ExecutableLocation& executableLocation() {
    static const ExecutableLocation location([]{
        std::wstring path(32768,L'\0');
        DWORD length=GetModuleFileNameW(nullptr,&path[0],static_cast<DWORD>(path.size()));
        path.resize(length<path.size()?length:0);
        return path;
    }());
    return location;
}
}
