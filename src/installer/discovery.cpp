#include "app.h"
#include <algorithm>
#include <cwctype>
#include <map>
#include <set>

namespace csfix {
namespace {
const Path layouts[] = {L"config/serverbrowser.vdf", L"config/rev_ServerBrowser.vdf",
                        L"platform/config/ServerBrowser.vdf"};
bool exists_file(const Path& p) { std::error_code e; return fs::is_regular_file(p, e); }
bool is_dir(const Path& p) { std::error_code e; return fs::is_directory(p, e); }
W lower(W s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c){ return wchar_t(towlower(c)); });
    return s;
}
bool looks_like_game(const Path& root) {
    if (exists_file(root/L"cstrike/liblist.gam") || (exists_file(root/L"hl.exe") && is_dir(root/L"cstrike"))) return true;
    return std::any_of(std::begin(layouts),std::end(layouts),[&](const Path& p){return exists_file(root/p);});
}
struct Node { std::string key, value; std::vector<Node> children; };
// Steam metadata has a different grammar from the favorites store. Read only
// double-quoted UTF-8 strings, nested objects and line comments used by these manifests.
class Metadata {
    std::string bytes;
    size_t i = 0;
    void space() {
        for (;;) {
            i = bytes.find_first_not_of(" \t\r\n", i);
            if (i == std::string::npos) { i = bytes.size(); return; }
            if (bytes.compare(i,2,"//")) return;
            i = bytes.find('\n',i);
            if (i == std::string::npos) { i = bytes.size(); return; }
        }
    }
    std::string string() {
        if (i >= bytes.size() || bytes[i++] != '"') throw Error("Invalid Steam manifest string.");
        std::string out;
        while (i < bytes.size()) {
            char c = bytes[i++];
            if (c == '"') return out;
            if (c == '\\' && i < bytes.size() && (bytes[i] == '"' || bytes[i] == '\\')) c = bytes[i++];
            if (static_cast<unsigned char>(c) < 32) throw Error("Invalid Steam manifest control byte.");
            out += c;
        }
        throw Error("Unterminated Steam manifest string.");
    }
    std::vector<Node> nodes(unsigned depth) {
        if (depth > 12) throw Error("Steam manifest exceeds nesting limit.");
        std::vector<Node> entries;
        for (;;) {
            space();
            if (i == bytes.size()) {
                if (depth) throw Error("Incomplete Steam manifest.");
                return entries;
            }
            if (depth && bytes[i] == '}') { ++i; return entries; }
            Node field;
            field.key = string();
            space();
            if (i < bytes.size() && bytes[i] == '{') { ++i; field.children = nodes(depth+1); }
            else field.value = string();
            entries.push_back(std::move(field));
        }
    }
public:
    explicit Metadata(const Path& path) : bytes(read(path, 1024*1024)) {
        if (!bytes.compare(0,3,"\xef\xbb\xbf")) i = 3;
    }
    std::vector<Node> parse() { return nodes(0); }
};
std::string value(const std::vector<Node>& fields, const char* key) {
    for (const auto& n : fields) if (!_stricmp(n.key.c_str(),key)) return n.value;
    return {};
}
std::vector<Path> child_dirs(const Path& root) {
    std::error_code ec;
    std::vector<Path> dirs;
    fs::directory_iterator it(root,fs::directory_options::skip_permission_denied,ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        auto attr = GetFileAttributesW(it->path().c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) &&
            !(attr & FILE_ATTRIBUTE_REPARSE_POINT)) dirs.push_back(it->path());
    }
    return dirs;
}
class Catalog {
    std::map<W,Path> games;
    std::set<W> libraries;
    std::map<W,Path> steam_clients;
    std::vector<Store> diagnostics;
    void add(const Path& p) {
        auto dir = fs::absolute(p).lexically_normal();
        games.emplace(lower(dir.native()), dir);
    }
    void library(const Path& base, const Path& client) {
        if (!libraries.insert(lower(base.native())+L"|"+lower(client.native())).second) return;
        auto apps = base/L"steamapps";
        auto manifest = apps/L"appmanifest_10.acf";
        if (exists_file(manifest)) {
            try {
                auto nodes = Metadata(manifest).parse();
                if (nodes.size()!=1 || _stricmp(nodes[0].key.c_str(),"AppState") ||
                    value(nodes[0].children,"appid")!="10") throw Error("Invalid Steam App 10 manifest.");
                Path dir = wide(value(nodes[0].children,"installdir"));
                if (dir.empty() || dir != dir.filename() || dir == L"." || dir == L".." ||
                    dir.native().find(L':') != W::npos) throw Error("Invalid Steam installation folder name.");
                auto game=apps/L"common"/dir;
                add(game);
                if (is_dir(client/L"userdata")) steam_clients[lower(fs::absolute(game).lexically_normal().native())]=client;
            } catch (const std::exception& e) { diagnostics.push_back({base,{}, e.what()}); }
        }
        for (const auto& p : child_dirs(apps/L"common")) if (looks_like_game(p)) add(p);
    }
public:
    void steam(const Path& base) {
        if (!is_dir(base)) return;
        library(base,base);
        auto folders = base/L"steamapps/libraryfolders.vdf";
        if (!exists_file(folders)) return;
        try {
            auto nodes = Metadata(folders).parse();
            if (nodes.size()!=1 || _stricmp(nodes[0].key.c_str(),"libraryfolders"))
                throw Error("Unsupported Steam libraryfolders metadata.");
            for (const auto& n : nodes[0].children) {
                if (n.key.empty() || n.key.find_first_not_of("0123456789") != std::string::npos) continue;
                Path lib = wide(n.children.empty() ? n.value : value(n.children,"path"));
                if (lib.is_absolute()) {
                    try { library(direct(lib),base); }
                    catch (const std::exception& e) { diagnostics.push_back({lib,{},e.what()}); }
                }
            }
        } catch (const std::exception& e) { diagnostics.push_back({base,{},e.what()}); }
    }
    void scan(const Path& base) {
        if (!is_dir(base)) return;
        if (looks_like_game(base)) add(base);
        if (is_dir(base/L"steamapps")) steam(base);
        for (const auto& dir : child_dirs(base)) {
            if (looks_like_game(dir)) add(dir);
            if (is_dir(dir/L"steamapps")) steam(dir);
        }
    }
    std::vector<Store> finish() {
        for (const auto& pair : games) {
            auto rows = inspect(pair.second);
            auto client=steam_clients.find(pair.first);
            if (client!=steam_clients.end() && std::none_of(rows.begin(),rows.end(),[](const Store& r){return r.problem.empty();})) {
                for (const auto& account : child_dirs(client->second/L"userdata")) {
                    Path shared=account/L"7/remote/serverbrowser_hist.vdf";
                    if (!exists_file(shared)) continue;
                    std::string kind;
                    try { merge(read(shared)); kind="compatible text schema"; }
                    catch (const std::exception&) { kind="unrecognized or unreadable schema"; }
                    rows.front().problem+=" Detected account-wide serverbrowser_hist.vdf ("+kind+"); read-only.";
                    break;
                }
            }
            diagnostics.insert(diagnostics.end(), rows.begin(), rows.end());
        }
        return diagnostics;
    }
};
}
std::vector<Store> inspect(const Path& root) {
    std::vector<Store> rows;
    Path game;
    try { game = direct(root); }
    catch (const std::exception& e) { return {{root,{},e.what()}}; }
    for (auto relative : layouts) {
        relative.make_preferred();
        if (!exists_file(game/relative)) continue;
        Store row{game,relative,{}};
        try {
            auto result = merge(read(row.file()));
            row.current = result.current;
            row.unique = result.favorites;
            row.history = result.history;
        } catch (const std::exception& e) { row.problem = e.what(); }
        rows.push_back(std::move(row));
    }
    if (rows.empty()) rows.push_back({game,{},"No supported game-local favorites file found. Shared Steam account stores are unsupported."});
    return rows;
}
Store select_store(const Path& root, const Path& relative) {
    auto rows = inspect(root);
    std::vector<Store> valid;
    for (const auto& r : rows) {
        if (!relative.empty() && !_wcsicmp(relative.generic_wstring().c_str(),r.relative.generic_wstring().c_str())) {
            if (!r.problem.empty()) throw Error(r.problem);
            return r;
        }
        if (r.problem.empty()) valid.push_back(r);
    }
    if (!relative.empty()) throw Error("Requested --store was not found among the recognized locations.");
    if (valid.empty()) throw Error(rows.front().problem);
    if (valid.size() > 1) throw Error("Multiple compatible stores. Select one with --store or choose its GUI row.");
    return valid.front();
}
std::vector<Store> discover(const Search& search) {
    Catalog catalog;
    for (const Path& p : search.roots) catalog.scan(direct(p));
    for (const Path& p : search.steam) catalog.steam(direct(p));
    if (search.roots.empty() && search.steam.empty()) {
        for (auto key : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
            for (DWORD view : {DWORD(RRF_SUBKEY_WOW6432KEY), DWORD(RRF_SUBKEY_WOW6464KEY)}) {
                wchar_t buf[32768];
                DWORD size = sizeof(buf);
                if (RegGetValueW(key,L"Software\\Valve\\Steam",key==HKEY_CURRENT_USER ? L"SteamPath":L"InstallPath",
                                 RRF_RT_REG_SZ | view,nullptr,buf,&size)==ERROR_SUCCESS) catalog.steam(buf);
            }
        }
        DWORD mask = GetLogicalDrives();
        for (unsigned i=0; i<26; ++i) if (mask & (1u<<i)) {
            W drive = L"A:\\";
            drive[0] = wchar_t(L'A'+i);
            auto type = GetDriveTypeW(drive.c_str());
            if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE) continue;
            catalog.scan(drive);
            for (auto folder : {L"Games",L"Portable",L"PortableApps"}) catalog.scan(Path(drive)/folder);
            for (auto folder : {L"SteamLibrary",L"Steam",L"Program Files (x86)/Steam",L"Program Files/Steam"})
                catalog.steam(Path(drive)/folder);
        }
    }
    return catalog.finish();
}
}
