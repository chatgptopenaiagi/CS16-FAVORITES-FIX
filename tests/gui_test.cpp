#include "app.h"
#include "controls.h"
#include <commctrl.h>
#include <fstream>
#include <iostream>

using namespace csfix;
namespace {
Path parent, library, first, second, input, backup, screenshot;
std::string original;
int step = 0;
std::string failure;
ULONGLONG deadline;
void check(bool value, const char* message) { if (!value) throw Error(message); }
W text(HWND w,int id) {
    auto h=GetDlgItem(w,id);
    W value(GetWindowTextLengthW(h)+1,L'\0');
    value.resize(GetWindowTextW(h,value.data(),static_cast<int>(value.size())));
    return value;
}
Path picker(HWND,bool folder,bool restore,const Path&) {
    return folder ? second : restore ? backup : input;
}
void click(HWND w,int id) {
    auto h=GetDlgItem(w,id);
    check(IsWindowEnabled(h)!=0,"Expected enabled control");
    SendMessageW(h,BM_CLICK,0,0);
}
void snapshot(HWND w) {
    RECT rect{};
    GetWindowRect(w,&rect);
    LONG width=rect.right-rect.left,height=rect.bottom-rect.top;
    HDC screen=GetDC(w), dc=CreateCompatibleDC(screen);
    BITMAPINFO info{};
    auto& header=info.bmiHeader;
    header.biSize=sizeof(header); header.biWidth=width; header.biHeight=height;
    header.biPlanes=1; header.biBitCount=32; header.biCompression=BI_RGB;
    void* bits=nullptr;
    auto bitmap=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    check(bitmap && bits,"Cannot allocate screenshot surface");
    auto previous=SelectObject(dc,bitmap);
    RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);
    check(PrintWindow(w,dc,2)!=0,"Cannot render installer window");
    GdiFlush();
    DWORD length=static_cast<DWORD>(width*height*4);
    BITMAPFILEHEADER file{};
    file.bfType=0x4d42; file.bfOffBits=sizeof(file)+sizeof(header); file.bfSize=file.bfOffBits+length;
    std::ofstream out(screenshot,std::ios::binary);
    out.write(reinterpret_cast<char*>(&file),sizeof(file));
    out.write(reinterpret_cast<char*>(&header),sizeof(header));
    out.write(static_cast<char*>(bits),length);
    check(out.good(),"Unable to save captured window");
    SelectObject(dc,previous); DeleteObject(bitmap); DeleteDC(dc); ReleaseDC(w,screen);
}
BOOL CALLBACK own_window(HWND h,LPARAM data) {
    wchar_t cls[64]{};
    GetClassNameW(h,cls,64);
    if (W(cls)!=L"CSFIX_Installer") return TRUE;
    *reinterpret_cast<HWND*>(data)=h;
    return FALSE;
}
void CALLBACK tick(HWND,UINT,UINT_PTR timer,DWORD) {
    HWND w=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),own_window,reinterpret_cast<LPARAM>(&w));
    if (!w) return;
    try {
        check(GetTickCount64()<deadline,"GUI operation timed out");
        if (!IsWindowEnabled(GetDlgItem(w,scan))) return; // worker still owns the request
        if (text(w,status)==L"Operation stopped") throw Error(utf8(text(w,report)));
        switch (step++) {
        case 0:
            check(ListView_GetItemCount(GetDlgItem(w,table))==2,"Discovery row count");
            ListView_SetItemState(GetDlgItem(w,table),0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
            click(w,choose_input); click(w,preview_btn); break;
        case 1:
            check(text(w,report).find(L"2  →  3")!=W::npos,"Preview counts");
            check(read(first/L"config/serverbrowser.vdf")==original,"Preview changed target");
            if (!screenshot.empty()) snapshot(w);
            click(w,commit_btn); break;
        case 2:
            check(text(w,status).find(L"verified")!=W::npos,"Missing write verification");
            for (const auto& file : fs::directory_iterator(first/L"config"))
                if (file.path().extension()==L".bak") backup=file.path();
            check(!backup.empty() && read(backup)==original,"Invalid GUI backup");
            click(w,restore_btn); break;
        case 3:
            check(text(w,status).find(L"Restore preview ready")!=W::npos,"Missing restore preview");
            click(w,commit_btn); break;
        case 4:
            check(read(first/L"config/serverbrowser.vdf")==original,"GUI restore differs from original");
            click(w,browse); break;
        case 5:
            check(text(w,report).find(second.native())!=W::npos,"Folder selection failed");
            KillTimer(nullptr,timer); PostMessageW(w,WM_CLOSE,0,0); break;
        }
    } catch (const std::exception& e) {
        failure=e.what(); KillTimer(nullptr,timer); PostMessageW(w,WM_CLOSE,0,0);
    }
}
}
int wmain(int argc,wchar_t** argv) {
    try {
        check(argc==1 || argc==3,"Usage: installer_gui_test [existing-fixture-parent screenshot.bmp]");
        parent=fs::canonical(argc==3?Path(argv[1]):fs::temp_directory_path());
        if (argc==3) screenshot=fs::absolute(argv[2]);
        library=parent/(argc==3?L"Test library":L"CSFIX-GUI-"+std::to_wstring(GetCurrentProcessId()));
        check(fs::create_directory(library),"Choose an unused GUI fixture directory");
        first=library/L"Classic"; second=library/L"Portable"; input=library/L"Practice servers.txt";
        for (auto game : {first,second}) fs::create_directories(game/L"config");
        std::string record="\"0\"{\"name\" \"Training\" \"address\" \"192.0.2.1:27015\" \"lastplayed\" \"0\" \"appID\" \"10\"}";
        original="\"filters\" { \"favorites\" {"+record+record+"} \"history\" {"+record+"} }";
        std::ofstream(first/L"config/serverbrowser.vdf",std::ios::binary)<<original;
        std::ofstream(second/L"config/serverbrowser.vdf")<<"\"filters\"{\"favorites\"{}\"history\"{}}";
        std::ofstream(input)<<"192.0.2.1:27015\n198.51.100.2:27015\n203.0.113.3:27015";
        deadline=GetTickCount64()+30000;
        check(SetTimer(nullptr,0,100,tick)!=0,"Cannot schedule GUI checks");
        gui(GetModuleHandleW(nullptr),Search{{library},{}},{},picker);
        check(failure.empty(),failure.c_str());
        check(step==6,"GUI exited before all operations completed");
        if (fs::canonical(library).parent_path()==parent) fs::remove_all(library);
        std::cout<<"GUI discovery, selection, TXT preview, apply, backup, restore and folder selection passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
