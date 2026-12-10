#include "app.h"
#include "controls.h"
#include <commctrl.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <thread>

namespace csfix {
namespace {
using Microsoft::WRL::ComPtr;
constexpr UINT completed = WM_APP+1;
constexpr COLORREF navy = RGB(26,46,66), paper = RGB(246,248,249), ink = RGB(27,45,58);
struct Response {
    std::vector<Store> rows;
    bool refresh{}, append{}, committed{};
    std::optional<Plan> plan;
    W message, details;
};
Path choose(HWND owner, bool folder, bool backup, const Path& start = {}) {
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))
        throw Error("Windows file picker is unavailable.");
    DWORD options{};
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR |
                       (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
    COMDLG_FILTERSPEC filter{backup ? L"CSFIX backups" : L"Server lists and favorites",
                             backup ? L"*.bak" : L"*.txt;*.vdf"};
    if (!folder) dialog->SetFileTypes(1,&filter);
    dialog->SetTitle(folder ? L"Select a Counter-Strike installation" :
                     backup ? L"Preview a configuration backup" : L"Select servers to import");
    if (!start.empty()) {
        ComPtr<IShellItem> dir;
        if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(),nullptr,IID_PPV_ARGS(&dir)))) dialog->SetFolder(dir.Get());
    }
    HRESULT hr = dialog->Show(owner);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return {};
    if (FAILED(hr)) throw Error("Windows file picker failed.");
    ComPtr<IShellItem> item;
    PWSTR name = nullptr;
    if (FAILED(dialog->GetResult(&item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&name)))
        throw Error("Cannot resolve the selected path.");
    Path result(name);
    CoTaskMemFree(name);
    return result;
}
struct Ui {
    HWND window{};
    HFONT normal{}, heading{}, section{};
    HBRUSH bg = CreateSolidBrush(paper), banner = CreateSolidBrush(navy);
    Search search;
    Path initial, input;
    FilePicker pick = choose;
    std::vector<Store> rows;
    std::optional<Plan> plan;
    bool busy{}, restoring{};
    int dpi=96;
    ~Ui() { for (auto f : {normal,heading,section}) DeleteObject(f); DeleteObject(bg); DeleteObject(banner); }
    int px(int n) const { return MulDiv(n,dpi,96); }
    HWND control(int id) const { return GetDlgItem(window,id); }
    void label(int id, const W& s) const { SetWindowTextW(control(id),s.c_str()); }
    HWND add(int id,LPCWSTR type,LPCWSTR text,DWORD style,HFONT font=nullptr,DWORD ext=0) {
        auto h=CreateWindowExW(ext,type,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,window,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if (!h) win_error("Create GUI control");
        SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(font?font:normal),TRUE);
        return h;
    }
    int selected() const { return ListView_GetNextItem(control(table),-1,LVNI_SELECTED); }
    void buttons() {
        int i=selected();
        bool row=i>=0 && static_cast<size_t>(i)<rows.size();
        bool usable=row && rows[i].problem.empty();
        for (auto id : {scan,browse,table,choose_input}) EnableWindow(control(id),!busy);
        EnableWindow(control(clear_input),!busy && !input.empty());
        EnableWindow(control(preview_btn),!busy && usable);
        EnableWindow(control(restore_btn),!busy && usable);
        EnableWindow(control(commit_btn),!busy && usable && plan.has_value() && plan->before!=plan->after);
        EnableWindow(control(open_game),!busy && row);
        EnableWindow(control(open_config),!busy && row && !rows[i].relative.empty());
    }
    void selection() {
        plan.reset(); restoring=false;
        label(commit_btn,L"Apply preview");
        int i=selected();
        if (i>=0 && static_cast<size_t>(i)<rows.size()) {
            const auto& r=rows[i];
            label(report,r.problem.empty()?L"Selected file\r\n"+r.file().native()+L"\r\n\r\nChoose Preview changes to inspect the result.":
                                         wide(r.problem)+L"\r\n"+r.file().native());
        } else label(report,L"Select a configuration or browse to a game folder.");
        buttons();
    }
    void start(W task,std::function<Response()> job) {
        if (busy) return;
        busy=true; buttons(); label(status,task);
        ShowWindow(control(progress),SW_SHOW);
        SendMessageW(control(progress),PBM_SETMARQUEE,TRUE,30);
        auto h=window;
        std::thread([h,job=std::move(job)] {
            auto result=std::make_unique<Response>();
            try { *result=job(); }
            catch (const std::exception& e) { result->message=L"Operation stopped"; result->details=wide(e.what()); }
            if (PostMessageW(h,completed,0,reinterpret_cast<LPARAM>(result.get()))) result.release();
        }).detach();
    }
    void load(Path root={}) {
        auto scope=search;
        start(L"Inspecting installation folders…",[root,scope] {
            Response r;
            r.refresh=true; r.append=!root.empty();
            r.rows=root.empty()?discover(scope):inspect(root);
            r.message=r.rows.empty()?L"No candidates found. Browse to an installation folder.":L"Discovery complete";
            return r;
        });
    }
    void render_rows(int focus) {
        auto list=control(table);
        ListView_DeleteAllItems(list);
        for (size_t i=0;i<rows.size();++i) {
            const auto& r=rows[i];
            W cells[]={r.root.native(),r.relative.native(),r.problem.empty()?std::to_wstring(r.current):L"—",
                       r.problem.empty()?std::to_wstring(r.history):L"—",r.problem.empty()?L"Compatible":L"Unsupported"};
            LVITEMW item{};
            item.mask=LVIF_TEXT; item.iItem=static_cast<int>(i); item.pszText=cells[0].data();
            ListView_InsertItem(list,&item);
            for (int col=1;col<5;++col) ListView_SetItemText(list,item.iItem,col,cells[col].data());
        }
        if (focus>=0 && static_cast<size_t>(focus)<rows.size()) {
            ListView_SetItemState(list,focus,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
            ListView_EnsureVisible(list,focus,FALSE);
        }
        selection();
    }
    void finish(Response& r) {
        busy=false;
        SendMessageW(control(progress),PBM_SETMARQUEE,FALSE,0);
        ShowWindow(control(progress),SW_HIDE);
        if (r.refresh) {
            int focus=0;
            if (r.append && !r.rows.empty()) {
                auto root=r.rows.front().root;
                rows.erase(std::remove_if(rows.begin(),rows.end(),[&](const Store& s){return same_path(s.root,root);}),rows.end());
                focus=static_cast<int>(rows.size());
            } else rows.clear();
            rows.insert(rows.end(),r.rows.begin(),r.rows.end());
            if (!r.append && rows.size()>1) focus=-1;
            if (r.append && r.rows.size()>1) focus=-1;
            render_rows(focus);
        } else if (r.committed && r.plan) {
            auto old=selected();
            if (old>=0) { rows[old].current=r.plan->result.favorites; rows[old].unique=r.plan->result.favorites;
                           rows[old].history=r.plan->result.history; }
            render_rows(old);
        } else plan=std::move(r.plan);
        if (!r.details.empty()) label(report,r.details);
        label(status,r.message);
        buttons();
    }
    void action(int id) {
        if (busy) return;
        int i=selected();
        if (id==scan) { load(initial); return; }
        if (id==browse) { auto p=pick(window,true,false,{}); if (!p.empty()) load(p); return; }
        if (id==choose_input || id==clear_input) {
            Path p;
            if (id==choose_input) { p=pick(window,false,false,{}); if (p.empty()) return; }
            input=p; label(input_path,input.empty()?L"Use current favorites only":input.native()); selection(); return;
        }
        if (i<0 || static_cast<size_t>(i)>=rows.size()) return;
        Store row=rows[i];
        if (id==open_game || id==open_config) {
            auto dir=direct(id==open_game?row.root:row.file().parent_path());
            if (!fs::is_directory(dir) || reinterpret_cast<INT_PTR>(ShellExecuteW(window,L"open",dir.c_str(),nullptr,nullptr,SW_SHOW))<=32)
                throw Error("Could not open folder in Explorer.");
            return;
        }
        if (!row.problem.empty()) return;
        if (id==preview_btn || id==restore_btn) {
            Path source=input;
            if (id==restore_btn) { source=pick(window,false,true,row.file().parent_path()); if (source.empty()) return; }
            restoring=id==restore_btn;
            label(commit_btn,restoring?L"Restore preview":L"Apply preview");
            start(L"Validating and computing SHA-256…",[row,source,id] {
                Response r;
                r.plan=id==restore_btn?recovery(row,source):preview(row,source);
                r.details=describe(*r.plan);
                r.message=r.plan->before==r.plan->after?L"Already current · no write needed":
                          id==restore_btn?L"Restore preview ready · review before restoring":L"Preview ready · review before applying";
                return r;
            });
        } else if (id==commit_btn && plan) {
            start(L"Checking target and saving verified backup…",[approved=*plan] {
                Response r;
                auto backup=apply(approved);
                r.plan=approved; r.committed=true;
                r.details=describe(approved)+L"\r\nBackup    "+backup.native();
                r.message=backup.empty()?L"Already current":L"Saved · on-disk SHA-256 verified";
                return r;
            });
        }
    }
    void build() {
        dpi=GetDpiForWindow(window);
        auto font=[&](int size,int weight) {
            return CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        };
        normal=font(15,FW_NORMAL); heading=font(28,FW_SEMIBOLD); section=font(17,FW_SEMIBOLD);
        add(title,L"STATIC",L"Counter-Strike Favorites",SS_LEFT,heading);
        add(version_label,L"STATIC",L"CSFIX   /   1.3.0",SS_RIGHT);
        add(installations,L"STATIC",L"Installations and storage",SS_LEFT,section);
        auto button=[&](int id,LPCWSTR text){add(id,L"BUTTON",text,WS_TABSTOP|BS_PUSHBUTTON);};
        button(scan,L"Discover"); button(browse,L"Browse folder…");
        auto list=add(table,WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,nullptr,WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        LPCWSTR cols[]={L"Installation folder",L"Configuration file",L"Favorites",L"History",L"Status"};
        for (int i=0;i<5;++i) {
            LVCOLUMNW col{}; col.mask=LVCF_TEXT|LVCF_WIDTH; col.cx=px(100); col.pszText=const_cast<LPWSTR>(cols[i]);
            ListView_InsertColumn(list,i,&col);
        }
        add(import_label,L"STATIC",L"Import source",SS_LEFT,section);
        add(input_path,L"EDIT",L"Use current favorites only",ES_READONLY|ES_AUTOHSCROLL,nullptr,WS_EX_CLIENTEDGE);
        button(choose_input,L"Choose file…"); button(clear_input,L"Clear");
        button(preview_btn,L"Preview changes"); button(commit_btn,L"Apply preview"); button(restore_btn,L"Restore backup…");
        button(open_game,L"Game folder"); button(open_config,L"Config folder");
        add(result_label,L"STATIC",L"Operation details",SS_LEFT,section);
        add(report,L"EDIT",L"",ES_READONLY|ES_MULTILINE|WS_VSCROLL|WS_TABSTOP,nullptr,WS_EX_CLIENTEDGE);
        add(progress,PROGRESS_CLASSW,L"",PBS_MARQUEE); add(status,L"STATIC",L"Ready",SS_LEFT);
        load(initial);
    }
    void layout() const {
        RECT rc{}; GetClientRect(window,&rc);
        int width=MulDiv(rc.right,96,dpi), height=MulDiv(rc.bottom,96,dpi);
        auto move=[&](int id,int x,int y,int w,int h){MoveWindow(control(id),px(x),px(y),px(w),px(h),TRUE);};
        int w=width-48;
        int grid=std::clamp((height-425)/2,116,226), y=126+grid;
        move(title,24,17,w-170,42); move(version_label,width-190,29,162,22);
        move(installations,24,86,320,26); move(scan,width-265,77,96,32); move(browse,width-160,77,136,32);
        move(table,24,117,w,grid);
        int cells[]={w-548,242,76,67,137};
        for (int i=0;i<5;++i) ListView_SetColumnWidth(control(table),i,px(cells[i]));
        move(import_label,24,y+9,w,25); move(input_path,24,y+39,w-209,30);
        move(choose_input,width-223,y+38,118,32); move(clear_input,width-97,y+38,73,32);
        move(preview_btn,24,y+85,145,35); move(commit_btn,177,y+85,138,35); move(restore_btn,323,y+85,144,35);
        move(open_game,width-258,y+85,110,35); move(open_config,width-141,y+85,117,35);
        move(result_label,24,y+138,w,26); move(report,24,y+168,w,std::max(64,height-y-219));
        move(status,24,height-35,w-170,24); move(progress,width-172,height-30,148,10);
    }
};
LRESULT CALLBACK procedure(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    auto u=reinterpret_cast<Ui*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if (msg==WM_NCCREATE) {
        u=static_cast<Ui*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        u->window=w; SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(u));
    }
    if (!u) return DefWindowProcW(w,msg,wp,lp);
    try {
        switch(msg) {
        case WM_CREATE: u->build(); return 0;
        case WM_SIZE: u->layout(); return 0;
        case WM_GETMINMAXINFO: {
            auto info=reinterpret_cast<MINMAXINFO*>(lp);
            info->ptMinTrackSize={u->px(805),u->px(655)}; return 0;
        }
        case WM_ERASEBKGND: {
            RECT rect{}; GetClientRect(w,&rect);
            auto dc=reinterpret_cast<HDC>(wp);
            FillRect(dc,&rect,u->bg); rect.bottom=u->px(66); FillRect(dc,&rect,u->banner); return 1;
        }
        case WM_CTLCOLORSTATIC: {
            auto dc=reinterpret_cast<HDC>(wp);
            int id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            bool top=id==title || id==version_label;
            if (id==input_path || id==report) { SetTextColor(dc,ink); SetBkColor(dc,RGB(255,255,255)); return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH)); }
            SetTextColor(dc,top?RGB(249,250,252):ink); SetBkMode(dc,TRANSPARENT);
            return reinterpret_cast<LRESULT>(top?u->banner:u->bg);
        }
        case WM_COMMAND: if (HIWORD(wp)==BN_CLICKED) u->action(LOWORD(wp)); return 0;
        case WM_NOTIFY: {
            auto notify=reinterpret_cast<NMHDR*>(lp);
            if (notify->idFrom==table && notify->code==LVN_ITEMCHANGED && !u->busy) u->selection();
            return 0;
        }
        case completed: { std::unique_ptr<Response> r(reinterpret_cast<Response*>(lp)); u->finish(*r); return 0; }
        case WM_CLOSE: if (!u->busy) DestroyWindow(w); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
    } catch (const std::exception& e) {
        u->label(status,L"Operation stopped"); u->label(report,wide(e.what()));
        if (msg==WM_CREATE) return -1;
        return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
}
int gui(HINSTANCE instance,const Search& search,const Path& initial,FilePicker picker) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) throw Error("Cannot initialize Windows shell.");
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&init);
    WNDCLASSW cls{}; cls.hInstance=instance; cls.lpszClassName=L"CSFIX_Installer";
    cls.lpfnWndProc=procedure; cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&cls)) win_error("Register window");
    Ui ui; ui.search=search; ui.initial=initial;
    if (picker) ui.pick=picker;
    auto dpi=GetDpiForSystem();
    HWND w=CreateWindowExW(0,cls.lpszClassName,L"CSFIX · Favorites Installer",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
                           CW_USEDEFAULT,CW_USEDEFAULT,MulDiv(1000,dpi,96),MulDiv(735,dpi,96),
                           nullptr,nullptr,instance,&ui);
    if (!w) win_error("Open installer window");
    ShowWindow(w,SW_SHOWNORMAL); UpdateWindow(w);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (!IsDialogMessageW(w,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    CoUninitialize();
    return 0;
}
}
