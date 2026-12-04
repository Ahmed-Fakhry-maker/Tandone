#pragma once
#include "task_time.h"
#include "../domain/task.h"

namespace dayapp {
// Native notification adapter: no service, network, or background process.
inline bool showTaskReminder(HWND owner, const Task& task) {
    std::wstring message=task.title+L"\n\nTask time: "+formattedTaskTime(task.dueAt)+
        L"\n\nDismiss this reminder with OK. Your task stays unfinished.";
    return MessageBoxW(owner,message.c_str(),L"Daylight task reminder",MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND)!=0;
}
}
