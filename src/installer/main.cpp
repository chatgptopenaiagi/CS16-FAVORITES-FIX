#include "app.h"
#include <shellapi.h>
#include <map>
#include <set>
#include <sstream>

namespace csfix {
namespace {
constexpr char help[] =
    "CSFIX Favorites Installer 1.3.0\n"
    "CSFIX-SETUP.exe                          Open the graphical installer\n"
    "  --gui [--game-root DIR | search options]\n"
    "  --discover [--scan-root DIR ...] [--steam-root DIR ...]\n"
    "  --game-root DIR [--store RELATIVE] (--preview | --apply) [--servers FILE.txt|FILE.vdf]\n"
    "  --game-root DIR [--store RELATIVE] --restore BACKUP.bak [--preview | --apply]\n"
    "  --apply also accepts --expect-source HEX and --expect-result HEX from a preview\n"
    "  --version | --help\n"
    "Discovery and file operations emit UTF-8 JSON. Restore defaults to preview.\n";
std::string json(const std::string& value) {
    std::string out = "\"";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') out += '\\';
        if (c < 32) {
            char seq[7];
            sprintf_s(seq,"\\u%04x",static_cast<unsigned>(c));
            out += seq;
        } else out += static_cast<char>(c);
    }
    return out + '"';
}
std::string path_json(const Path& p) { return json(utf8(p.native())); }
void print(const std::string& s, DWORD stream = STD_OUTPUT_HANDLE) {
    HANDLE h = GetStdHandle(stream);
    if (!h || h == INVALID_HANDLE_VALUE) { AttachConsole(ATTACH_PARENT_PROCESS); h = GetStdHandle(stream); }
    DWORD n{}, mode{};
    if (GetConsoleMode(h,&mode)) {
        auto w = wide(s);
        WriteConsoleW(h,w.data(),static_cast<DWORD>(w.size()),&n,nullptr);
    } else WriteFile(h,s.data(),static_cast<DWORD>(s.size()),&n,nullptr);
}
struct Usage : Error { using Error::Error; };
int run(HINSTANCE instance, int argc, wchar_t** argv) {
    if (argc == 1) return gui(instance,{},{});
    if (argc == 2 && W(argv[1]) == L"--help") { print(help); return 0; }
    if (argc == 2 && W(argv[1]) == L"--version") { print("CSFIX-SETUP 1.3.0 (storage ABI 1)\n"); return 0; }
    Search search;
    std::map<W,W> values;
    std::set<W> flags;
    for (int i=1; i<argc; ++i) {
        W key = argv[i];
        if (key==L"--gui" || key==L"--discover" || key==L"--apply" || key==L"--preview") {
            if (!flags.insert(key).second) throw Usage("Repeated option.");
        } else if (key==L"--scan-root" || key==L"--steam-root" || key==L"--game-root" || key==L"--store" ||
                   key==L"--servers" || key==L"--restore" || key==L"--expect-source" || key==L"--expect-result") {
            if (++i==argc || !*argv[i] || W(argv[i]).rfind(L"--",0)==0) throw Usage("Option requires a value.");
            if (key==L"--scan-root") search.roots.emplace_back(argv[i]);
            else if (key==L"--steam-root") search.steam.emplace_back(argv[i]);
            else if (!values.emplace(key,argv[i]).second) throw Usage("Repeated option.");
        } else throw Usage("Unrecognized option. Use --help.");
    }
    bool scoped = !search.roots.empty() || !search.steam.empty();
    if (flags.count(L"--gui") || flags.count(L"--discover")) {
        bool graphical = flags.count(L"--gui") != 0;
        if (flags.size()!=1 || (!values.empty() && (!graphical || scoped || values.size()!=1 || !values.count(L"--game-root"))))
            throw Usage("Invalid discovery or GUI option combination.");
        if (graphical) return gui(instance,search,values[L"--game-root"]);
        std::string out = "[";
        for (const auto& r : discover(search)) {
            if (out.size()>1) out += ',';
            out += "{\"root\":" + path_json(r.root) + ",\"store\":" + path_json(r.relative) +
                   ",\"supported\":" + (r.problem.empty()?"true":"false") + ",\"favorites\":" +
                   (r.problem.empty()?std::to_string(r.current):"null") + ",\"history\":" +
                   (r.problem.empty()?std::to_string(r.history):"null") + ",\"diagnostic\":" + json(r.problem) + "}";
        }
        print(out+"]\n");
        return 0;
    }
    bool write = flags.count(L"--apply") != 0;
    bool restore = values.count(L"--restore") != 0;
    if (scoped || !values.count(L"--game-root") || flags.size()>1 || (!restore && flags.empty()) ||
        (restore && values.count(L"--servers")) || (!write && (values.count(L"--expect-source") || values.count(L"--expect-result"))))
        throw Usage("Invalid operation. Use --help for the supported combinations.");
    auto store = select_store(values[L"--game-root"],values[L"--store"]);
    auto plan = restore ? recovery(store,values[L"--restore"]) : preview(store,values[L"--servers"]);
    for (auto key : {L"--expect-source",L"--expect-result"}) {
        auto it = values.find(key);
        if (it != values.end() && _wcsicmp(it->second.c_str(),wide(it->first==L"--expect-source"?plan.before:plan.after).c_str()))
            throw Error("Preview digest mismatch. Review the current input and result.");
    }
    Path backup;
    if (write) backup = apply(plan);
    const auto& r = plan.result;
    std::ostringstream out;
    out << "{\"mode\":" << json(write?(restore?"restore":"apply"):"preview")
        << ",\"target\":" << path_json(store.file()) << ",\"current\":" << r.current
        << ",\"favorites\":" << r.favorites << ",\"history\":" << r.history
        << ",\"added\":" << r.added << ",\"existing_duplicates\":" << r.existing_duplicates
        << ",\"import_duplicates\":" << r.import_duplicates << ",\"excluded_import_history\":" << r.donor_history
        << ",\"changed\":" << (plan.before!=plan.after?"true":"false")
        << ",\"source_sha256\":" << json(plan.before) << ",\"result_sha256\":" << json(plan.after)
        << ",\"backup\":" << (backup.empty()?"null":path_json(backup)) << "}\n";
    print(out.str());
    return 0;
}
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int) {
    int argc{};
    auto argv = CommandLineToArgvW(GetCommandLineW(),&argc);
    if (!argv) return 1;
    int rc = 1;
    try { rc = csfix::run(instance,argc,argv); }
    catch (const std::exception& e) {
        csfix::print("{\"error\":" + csfix::json(e.what()) + "}\n",STD_ERROR_HANDLE);
        rc = dynamic_cast<const csfix::Usage*>(&e) ? 2 : 1;
    }
    LocalFree(argv);
    return rc;
}
