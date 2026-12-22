#pragma once
#include "../platform/windows_util.h"

namespace dayapp { namespace ui {
// Native modal dialog: standard focus, text selection, scrolling, Enter and Escape.
// Returns true only when Windows successfully displayed and dismissed the dialog.
bool showMessage(HWND owner, const std::wstring& caption, const std::wstring& heading,
                 const std::wstring& body, bool error = false);
// Like showMessage, but above all apps, centered on the active screen and given keyboard focus
// even while Tandone is minimized or running only in the tray. Disables owner while shown.
bool showAlert(HWND owner, const std::wstring& caption, const std::wstring& heading,
               const std::wstring& body);
// Returns true when the person chooses the action button; Cancel is the default.
bool confirmMessage(HWND owner, const std::wstring& caption, const std::wstring& heading,
                    const std::wstring& body, const std::wstring& action = L"Reset stopwatch");
} }
