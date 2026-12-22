#include "message_dialog.h"
#include "theme.h"
#include "responsive_layout.h"
#include <vector>
#include <cstring>

namespace dayapp { namespace ui {
namespace {
const UINT_PTR alertTimer=1;
RECT activeWorkArea() {
    HWND active=GetForegroundWindow();POINT cursor{};
    HMONITOR monitor=active?MonitorFromWindow(active,MONITOR_DEFAULTTONEAREST):
        (GetCursorPos(&cursor)?MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(nullptr,MONITOR_DEFAULTTOPRIMARY));
    MONITORINFO info{};info.cbSize=sizeof(info);GetMonitorInfoW(monitor,&info);return info.rcWork;
}
// Windows only lets the foreground app activate windows; sharing its input queue briefly lets a
// background reminder take keyboard focus. If Windows still refuses, flash the taskbar button.
void forceForeground(HWND window) {
    HWND active=GetForegroundWindow();
    DWORD self=GetCurrentThreadId(),other=active?GetWindowThreadProcessId(active,nullptr):0;
    bool attached=other&&other!=self&&AttachThreadInput(self,other,TRUE);
    BringWindowToTop(window);SetForegroundWindow(window);SetActiveWindow(window);
    if(attached)AttachThreadInput(self,other,FALSE);
    if(GetForegroundWindow()!=window) {
        FLASHWINFO flash{sizeof(flash),window,FLASHW_ALL|FLASHW_TIMERNOFG,0,0};FlashWindowEx(&flash);
    }
}
struct MessageDialog {
    const std::wstring& caption;
    const std::wstring& heading;
    const std::wstring& body;
    bool error,question,alert;
    std::wstring action;
    Palette palette;
    HFONT normal=nullptr, headingFont=nullptr, buttonFont=nullptr;
    HBRUSH background=nullptr;
    HWND text=nullptr, close=nullptr, cancel=nullptr;
    int dpi=96;
    explicit MessageDialog(const std::wstring& caption, const std::wstring& heading,
                           const std::wstring& body, bool error, bool question, bool alert, const std::wstring& action)
        : caption(caption), heading(heading), body(body), error(error),question(question),alert(alert),action(action) { palette.update(); }
    ~MessageDialog() {
        for(HFONT font:{normal,headingFont,buttonFont})if(font)DeleteObject(font);
        if(background)DeleteObject(background);
    }
    int px(int value) const { return MulDiv(value,dpi,96); }
    HFONT font(int size,int weight=FW_NORMAL) const {
        return CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    }
    void fonts() {
        for(HFONT f:{normal,headingFont,buttonFont})if(f)DeleteObject(f);
        normal=font(14);headingFont=font(22,FW_SEMIBOLD);buttonFont=font(14,FW_SEMIBOLD);
        if(text)SendMessageW(text,WM_SETFONT,reinterpret_cast<WPARAM>(normal),TRUE);
        for(HWND c:{close,cancel})if(c)SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(buttonFont),TRUE);
    }
    void layout(HWND window) {
        RECT r{};GetClientRect(window,&r);
        int textHeight=std::max(px(20),static_cast<int>(r.bottom)-px(218));
        MoveWindow(text,px(28),px(134),std::max(px(1),static_cast<int>(r.right)-px(56)),textHeight,TRUE);
        HDC dc=GetDC(text);auto old=SelectObject(dc,normal);TEXTMETRICW metrics{};GetTextMetricsW(dc,&metrics);SelectObject(dc,old);ReleaseDC(text,dc);
        ShowScrollBar(text,SB_VERT,SendMessageW(text,EM_GETLINECOUNT,0,0)*metrics.tmHeight>textHeight);
        int actionWidth=question?154:108;
        MoveWindow(close,r.right-px(28+actionWidth),r.bottom-px(60),px(actionWidth),px(36),TRUE);
        if(cancel)MoveWindow(cancel,r.right-px(28+actionWidth+12+96),r.bottom-px(60),px(96),px(36),TRUE);
        InvalidateRect(window,nullptr,TRUE);
    }
    void paint(HWND window,HDC dc) {
        RECT r{};GetClientRect(window,&r);fill(dc,r,palette.canvas);
        RECT header=r;header.bottom=px(112);fill(dc,header,palette.rail);
        RECT mark={px(28),px(28),px(72),px(72)};
        rounded(dc,mark,static_cast<float>(px(11)),error?palette.danger:palette.accent,palette.accent,false);
        icon(dc,error?Icon::Info:Icon::Check,static_cast<float>(px(38)),static_cast<float>(px(38)),static_cast<float>(px(24)),palette.accentText);
        RECT title={px(88),px(22),r.right-px(28),px(78)};
        auto old=SelectObject(dc,headingFont);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,palette.railText);
        DrawTextW(dc,heading.c_str(),-1,&title,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS|DT_NOPREFIX);SelectObject(dc,old);
        title.top=px(82);title.bottom=px(104);
        label(dc,L"Tandone  /  A little less to do.",title,normal,palette.railMuted);
        RECT line={px(28),r.bottom-px(80),r.right-px(28),r.bottom-px(80)+1};fill(dc,line,palette.line);
    }
    static INT_PTR CALLBACK procedure(HWND window,UINT message,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<MessageDialog*>(GetWindowLongPtrW(window,DWLP_USER));
        if(message==WM_INITDIALOG) {
            self=reinterpret_cast<MessageDialog*>(l);SetWindowLongPtrW(window,DWLP_USER,l);
            self->dpi=windowDpi(window);self->fonts();
            self->background=CreateSolidBrush(self->palette.canvas);
            SetWindowTextW(window,self->caption.c_str());
            SendMessageW(window,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1))));
            std::wstring bodyText;
            for(wchar_t c:self->body) { if(c==L'\n'&&(bodyText.empty()||bodyText.back()!=L'\r'))bodyText+=L'\r'; bodyText+=c; }
            self->text=CreateWindowExW(0,L"EDIT",bodyText.c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,
                0,0,0,0,window,reinterpret_cast<HMENU>(100),nullptr,nullptr);
            SendMessageW(self->text,WM_SETFONT,reinterpret_cast<WPARAM>(self->normal),TRUE);
            SendMessageW(self->text,EM_SETSEL,0,0);
            self->close=CreateWindowExW(0,L"BUTTON",self->question?self->action.c_str():L"OK",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
                0,0,0,0,window,reinterpret_cast<HMENU>(self->question?IDYES:IDOK),nullptr,nullptr);
            SendMessageW(self->close,WM_SETFONT,reinterpret_cast<WPARAM>(self->buttonFont),TRUE);
            if(self->question)self->cancel=CreateWindowExW(0,L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
                0,0,0,0,window,reinterpret_cast<HMENU>(IDCANCEL),nullptr,nullptr);
            self->fonts();
            SendMessageW(window,DM_SETDEFID,self->question?IDCANCEL:IDOK,0);
            HWND parent=GetWindow(window,GW_OWNER);
            RECT work=monitorWorkArea(parent),owner{};
            if(self->alert) {
                // Center on the screen the person is using, not on Tandone's (possibly hidden) window.
                work=activeWorkArea();
                SetWindowPos(window,nullptr,work.left,work.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
                self->dpi=windowDpi(window);self->fonts();
            }
            if(!parent||IsIconic(parent)||!GetWindowRect(parent,&owner))owner=work;
            int lines=1+static_cast<int>(std::count(self->body.begin(),self->body.end(),L'\n'));
            int width=std::min(self->px(650),static_cast<int>(work.right-work.left));
            int height=std::min(self->px(std::min(690,std::max(360,lines*21+240))),static_cast<int>(work.bottom-work.top));
            int x=std::max(work.left,std::min(work.right-width,owner.left+(owner.right-owner.left-width)/2));
            int y=std::max(work.top,std::min(work.bottom-height,owner.top+(owner.bottom-owner.top-height)/2));
            SetWindowPos(window,self->alert?HWND_TOPMOST:HWND_TOP,x,y,width,height,self->alert?SWP_SHOWWINDOW:0);self->layout(window);
            SetFocus(self->question?self->cancel:self->close);
            if(self->alert){forceForeground(window);SetTimer(window,alertTimer,1500,nullptr);}
            else SetForegroundWindow(window);
            return FALSE;
        }
        if(!self)return FALSE;
        switch(message) {
        case WM_COMMAND:if(LOWORD(w)==IDOK||LOWORD(w)==IDYES||LOWORD(w)==IDCANCEL){EndDialog(window,self->question?LOWORD(w):IDOK);return TRUE;}break;
        case WM_CLOSE:EndDialog(window,self->question?IDCANCEL:IDOK);return TRUE;
        case WM_TIMER:
            // Stay above windows that become topmost later, such as a video entering full screen.
            if(w==alertTimer)SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
            return TRUE;
        case WM_DESTROY:if(self->alert)KillTimer(window,alertTimer);break;
        case WM_SIZE:if(w!=SIZE_MINIMIZED)self->layout(window);return TRUE;
        case WM_GETMINMAXINFO:minimumClientSize(window,l,self->dpi,360,240);return TRUE;
        case 0x02E0:{self->dpi=HIWORD(w);self->fonts();auto r=reinterpret_cast<RECT*>(l);
            SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);self->layout(window);return TRUE;}
        case WM_SETTINGCHANGE:
            self->palette=Palette{};self->palette.update();DeleteObject(self->background);
            self->background=CreateSolidBrush(self->palette.canvas);
            RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);return TRUE;
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT: {
            HDC dc=reinterpret_cast<HDC>(w);SetTextColor(dc,self->palette.text);SetBkColor(dc,self->palette.canvas);
            return reinterpret_cast<INT_PTR>(self->background);}
        case WM_DRAWITEM: {
            auto item=reinterpret_cast<DRAWITEMSTRUCT*>(l);
            if(item->CtlID!=IDOK&&item->CtlID!=IDYES&&item->CtlID!=IDCANCEL)break;
            fill(item->hDC,item->rcItem,self->palette.canvas);
            bool secondary=item->CtlID==IDCANCEL;
            COLORREF bg=secondary?item->itemState&ODS_SELECTED?self->palette.selected:self->palette.surface:
                item->itemState&ODS_SELECTED?self->palette.accentPressed:self->palette.accent;
            rounded(item->hDC,item->rcItem,static_cast<float>(self->px(9)),bg,secondary?self->palette.line:bg,secondary);
            label(item->hDC,windowText(item->hwndItem),item->rcItem,self->buttonFont,secondary?self->palette.text:self->palette.accentText,DT_CENTER);
            if(item->itemState&ODS_FOCUS){RECT r=item->rcItem;InflateRect(&r,-self->px(3),-self->px(3));DrawFocusRect(item->hDC,&r);}return TRUE;}
        case WM_PAINT: {PAINTSTRUCT state{};HDC dc=BeginPaint(window,&state);self->paint(window,dc);EndPaint(window,&state);return TRUE;}
        case WM_ERASEBKGND:return TRUE;
        }
        return FALSE;
    }
};
}
static INT_PTR runMessage(HWND owner,const std::wstring& caption,const std::wstring& heading,const std::wstring& body,bool error,bool question,bool alert=false,const std::wstring& action=L"OK") {
    MessageDialog state(caption,heading,body,error,question,alert,action);
    DLGTEMPLATE dialog{};dialog.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX|WS_CLIPCHILDREN|DS_MODALFRAME|DS_CENTER;
    dialog.dwExtendedStyle=WS_EX_CONTROLPARENT|(alert?WS_EX_TOPMOST|WS_EX_APPWINDOW:0);dialog.cx=400;dialog.cy=260;
    std::vector<WORD> memory((sizeof(dialog)+3*sizeof(WORD)+sizeof(WORD)-1)/sizeof(WORD),0);
    std::memcpy(memory.data(),&dialog,sizeof(dialog));
    if(error)MessageBeep(MB_ICONERROR);
    // An alert has no owner, so a hidden or minimized Tandone window cannot hide it; the windows
    // it would have disabled are disabled here instead, keeping the reminder modal.
    std::vector<HWND> disabled;
    if(alert&&owner)for(HWND w:{owner,GetAncestor(owner,GA_ROOTOWNER)})
        if(w&&IsWindowEnabled(w)){EnableWindow(w,FALSE);disabled.push_back(w);}
    HWND parent=alert?nullptr:owner;
    INT_PTR result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<DLGTEMPLATE*>(memory.data()),parent,MessageDialog::procedure,reinterpret_cast<LPARAM>(&state));
    if(result==-1) result=MessageBoxW(parent,body.c_str(),caption.c_str(),question?MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2:
        MB_OK|(error?MB_ICONERROR:MB_ICONINFORMATION)|(alert?MB_TOPMOST|MB_SETFOREGROUND|MB_SYSTEMMODAL:0));
    for(HWND w:disabled)EnableWindow(w,TRUE);
    return result;
}
bool showMessage(HWND owner,const std::wstring& caption,const std::wstring& heading,const std::wstring& body,bool error) {
    return runMessage(owner,caption,heading,body,error,false)==IDOK;
}
bool showAlert(HWND owner,const std::wstring& caption,const std::wstring& heading,const std::wstring& body) {
    return runMessage(owner,caption,heading,body,false,false,true)==IDOK;
}
bool confirmMessage(HWND owner,const std::wstring& caption,const std::wstring& heading,const std::wstring& body,const std::wstring& action) {
    return runMessage(owner,caption,heading,body,false,true,false,action)==IDYES;
}
} }
