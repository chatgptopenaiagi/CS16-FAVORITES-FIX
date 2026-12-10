#include "app.h"
#include <bcrypt.h>
#include <tlhelp32.h>
#include <objbase.h>
#include <algorithm>
#include <cwctype>
#include <sstream>
#include <system_error>

namespace csfix {
namespace {
struct Handle {
    HANDLE value;
    explicit Handle(HANDLE h) : value(h) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
std::string read_handle(HANDLE h, size_t limit) {
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size)) win_error("Read file size");
    if (size.QuadPart < 0 || static_cast<unsigned long long>(size.QuadPart) > limit)
        throw Error("File exceeds size limit.");
    std::string bytes(static_cast<size_t>(size.QuadPart), '\0');
    DWORD n = 0;
    if (!ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &n, nullptr)) win_error("Read file");
    if (n != bytes.size()) throw Error("Incomplete file read.");
    return bytes;
}
void create_verified(const Path& path, const std::string& bytes, const std::string& digest) {
    Handle h(CreateFileW(path.c_str(), GENERIC_WRITE | GENERIC_READ, FILE_SHARE_READ, nullptr,
                         CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (h.value == INVALID_HANDLE_VALUE) win_error("Create new backup or staging file");
    DWORD n{};
    if (!WriteFile(h.value, bytes.data(), static_cast<DWORD>(bytes.size()), &n, nullptr) ||
        n != bytes.size() || !FlushFileBuffers(h.value)) win_error("Write and flush file");
    LARGE_INTEGER zero{};
    if (!SetFilePointerEx(h.value, zero, nullptr, FILE_BEGIN)) win_error("Rewind file");
    if (sha(read_handle(h.value, 4 * 1024 * 1024)) != digest) throw Error("File digest verification failed.");
}
W guid() {
    GUID id{};
    wchar_t text[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, text, 40)) throw Error("Cannot allocate backup name.");
    W compact;
    for (wchar_t c : W(text)) if (iswxdigit(c)) compact += c;
    return compact;
}
void require_closed(const Path& root) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snapshot.value == INVALID_HANDLE_VALUE) win_error("Inspect game processes");
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (!Process32FirstW(snapshot.value, &entry)) win_error("Enumerate game processes");
    do {
        W name = entry.szExeFile;
        if (_wcsicmp(name.c_str(), L"hl.exe") && _wcsicmp(name.c_str(), L"cstrike.exe") &&
            _wcsicmp(name.c_str(), L"cs16.exe") && _wcsicmp(name.c_str(), L"hl1.exe")) continue;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID));
        if (!process.value && GetLastError() == ERROR_INVALID_PARAMETER) continue;
        wchar_t exe[32768];
        DWORD length = ARRAYSIZE(exe);
        if (!process.value || !QueryFullProcessImageNameW(process.value, 0, exe, &length))
            throw Error("Cannot identify a running game process. Close the game and retry.");
        for (auto dir = Path(exe).parent_path(); !dir.empty(); dir = dir.parent_path()) {
            if (same_path(dir, root)) throw Error("Close the game in the selected installation before applying.");
            if (dir == dir.root_path()) break;
        }
    } while (Process32NextW(snapshot.value, &entry));
    if (GetLastError() != ERROR_NO_MORE_FILES) win_error("Finish process scan");
}
}
std::string utf8(const W& str) {
    if (str.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, str.data(), static_cast<int>(str.size()), nullptr, 0, nullptr, nullptr);
    if (!n) throw Error("Invalid Unicode path.");
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), s.data(), n, nullptr, nullptr);
    return s;
}
W wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (!n) return L"Unrecognized text encoding.";
    W str(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), str.data(), n);
    return str;
}
void win_error(const char* operation, DWORD code) {
    wchar_t message[512]{};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, message, 512, nullptr);
    W reason(message);
    while (!reason.empty() && iswspace(reason.back())) reason.pop_back();
    throw Error(std::string(operation) + " (Windows " + std::to_string(code) + "): " + utf8(reason));
}
bool same_path(const Path& a, const Path& b) {
    std::error_code ec;
    return fs::equivalent(a, b, ec) || CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}
Path direct(const Path& input) {
    Path p = fs::absolute(input).lexically_normal();
    p.make_preferred();
    const W s = p.native();
    if (s.size() < 3 || !iswalpha(s[0]) || s[1] != L':' || s[2] != L'\\' ||
        s.find(L':', 2) != W::npos || GetDriveTypeW(p.root_path().c_str()) == DRIVE_REMOTE)
        throw Error("Choose a direct local drive path.");
    for (Path dir = p; ; dir = dir.parent_path()) {
        auto attr = GetFileAttributesW(dir.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES) win_error("Inspect local path");
        if (attr & FILE_ATTRIBUTE_REPARSE_POINT) throw Error("Reparse points are unsupported. Select the direct path.");
        if (dir == dir.root_path()) break;
    }
    return p;
}
std::string read(const Path& path, size_t limit) {
    Handle h(CreateFileW(direct(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (h.value == INVALID_HANDLE_VALUE) win_error("Open file for reading");
    return read_handle(h.value, limit);
}
std::string sha(const std::string& bytes) {
    BCRYPT_ALG_HANDLE alg{};
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        throw Error("SHA-256 provider unavailable.");
    UCHAR digest[32];
    auto status = BCryptHash(alg, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),
                             static_cast<ULONG>(bytes.size()), digest, sizeof(digest));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (status < 0) throw Error("SHA-256 calculation failed.");
    static constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (unsigned byte : digest) { result += hex[byte >> 4]; result += hex[byte & 15]; }
    return result;
}
Plan preview(const Store& store, const Path& list) {
    auto original = read(store.file());
    std::string input;
    Input format = Input::text;
    if (!list.empty()) {
        if (!_wcsicmp(list.extension().c_str(), L".vdf")) format = Input::vdf;
        else if (_wcsicmp(list.extension().c_str(), L".txt")) throw Error("Choose a .txt or supported .vdf import.");
        input = read(list, format == Input::text ? 128 * 1024 : 4 * 1024 * 1024);
        if (format == Input::text && input.compare(0, 3, "\xef\xbb\xbf") == 0) input.erase(0, 3);
    }
    auto parsed = merge(original, input, format);
    auto hash = sha(parsed.bytes);
    return {store, std::move(parsed), sha(original), hash};
}
Plan recovery(const Store& store, const Path& selected) {
    auto backup = direct(selected);
    W name = backup.filename().native(), prefix = store.file().filename().native() + L".csfix-";
    if (!same_path(backup.parent_path(), store.file().parent_path()) ||
        name.size() != prefix.size() + 32 + 1 + 64 + 4 || _wcsnicmp(name.c_str(), prefix.c_str(), prefix.size()) ||
        name[prefix.size()+32] != L'.' || name.substr(name.size()-4) != L".bak" ||
        !std::all_of(name.begin()+prefix.size(), name.begin()+prefix.size()+32, [](wchar_t c){return !!iswxdigit(c);}))
        throw Error("Choose a CSFIX 1.3 backup belonging to this store.");
    auto bytes = read(backup);
    auto hash = sha(bytes);
    if (utf8(name.substr(prefix.size()+33,64)) != hash) throw Error("Backup SHA-256 mismatch.");
    auto original = read(store.file());
    auto current = merge(original);
    auto parsed = merge(bytes);
    parsed.favorites = parsed.current; // exact restoration retains original duplicates
    parsed.current = current.current;
    parsed.existing_duplicates = 0;
    parsed.bytes = std::move(bytes);
    return {store, std::move(parsed), sha(original), hash};
}
Path apply(const Plan& plan, void (*after_staging)()) {
    auto file = direct(plan.store.file());
    require_closed(plan.store.root);
    if (GetFileAttributesW(file.c_str()) & FILE_ATTRIBUTE_READONLY) throw Error("Selected configuration is read-only.");
    auto lockPath = file.native() + L".csfix.lock";
    Handle lock(CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW,
                            FILE_FLAG_DELETE_ON_CLOSE, nullptr));
    if (lock.value == INVALID_HANDLE_VALUE) win_error("Acquire store lock (busy or unwritable directory)");
    auto original = read(file);
    if (sha(original) != plan.before) throw Error("Configuration changed since preview. Preview again.");
    if (plan.before == plan.after) return {};
    auto stem = file.native() + L".csfix-" + guid();
    Path backup = stem + L"." + wide(plan.before) + L".bak";
    Path temp = stem + L".tmp", displaced = stem + L".previous";
    create_verified(backup, original, plan.before);
    try {
        create_verified(temp, plan.result.bytes, plan.after);
        if (after_staging) after_staging();
        require_closed(plan.store.root);
        if (sha(read(file)) != plan.before) throw Error("Configuration changed during staging.");
        if (!ReplaceFileW(file.c_str(), temp.c_str(), displaced.c_str(), 0, nullptr, nullptr)) {
            DWORD code = GetLastError();
            if (code == ERROR_UNABLE_TO_MOVE_REPLACEMENT_2 && sha(read(displaced)) == plan.before) {
                // This documented failure can rename the old target. Move it back
                // only if the target name is still free. Always retain the backup.
                if (!MoveFileW(displaced.c_str(), file.c_str())) win_error("Recover displaced configuration");
            }
            win_error("Replace configuration", code);
        }
        if (sha(read(backup)) != plan.before || sha(read(displaced)) != plan.before || sha(read(file)) != plan.after)
            throw Error("Replacement verification mismatch. Inspect the saved preimages.");
        if (!DeleteFileW(displaced.c_str())) win_error("Clean up verified displaced copy");
    } catch (const std::exception& e) {
        DeleteFileW(temp.c_str());
        throw Error(std::string(e.what()) + " Verified backup: " + utf8(backup.native()));
    }
    return backup;
}
W describe(const Plan& p) {
    std::wostringstream out;
    out << L"Configuration    " << p.store.file().native()
        << L"\r\nFavorites    " << p.result.current << L"  →  " << p.result.favorites
        << L"       History    " << p.result.history
        << L"\r\nAdded    " << p.result.added << L"       Existing duplicates removed    " << p.result.existing_duplicates
        << L"       Import duplicates skipped    " << p.result.import_duplicates
        << L"\r\nImport history excluded    " << p.result.donor_history
        << L"\r\nSource SHA-256    " << wide(p.before) << L"\r\nResult SHA-256    " << wide(p.after);
    return out.str();
}
}
