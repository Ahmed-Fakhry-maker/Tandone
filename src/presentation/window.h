#pragma once
#include "../platform/windows_util.h"
#include "../application/task_service.h"
#include <commctrl.h>
#include <memory>

namespace dayapp {
class MainWindow {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    MainWindow(TaskRepository& repository, std::wstring dataDirectory);
    ~MainWindow();
    HWND create(HINSTANCE instance, int showCommand);
    bool translate(MSG& message);
};
}
