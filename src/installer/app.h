#pragma once
#include "merge.h"
#include <windows.h>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace csfix {
namespace fs = std::filesystem;
using Path = fs::path;
using W = std::wstring;
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
std::string utf8(const W& text);
W wide(const std::string& text);
[[noreturn]] void win_error(const char* operation, DWORD code = GetLastError());
std::string read(const Path& path, size_t limit = 4 * 1024 * 1024);
std::string sha(const std::string& bytes);
Path direct(const Path& path);
bool same_path(const Path& a, const Path& b);
struct Store {
    Path root, relative;
    std::string problem;
    unsigned current{}, unique{}, history{};
    Path file() const { return root / relative; }
};
struct Search { std::vector<Path> roots, steam; };
std::vector<Store> inspect(const Path& root);
std::vector<Store> discover(const Search& search);
Store select_store(const Path& root, const Path& relative);
struct Plan {
    Store store;
    Merge result;
    std::string before, after;
};
Plan preview(const Store& store, const Path& list);
Plan recovery(const Store& store, const Path& backup);
Path apply(const Plan& plan, void (*after_staging)() = nullptr);
W describe(const Plan& plan);
using FilePicker = Path (*)(HWND, bool, bool, const Path&);
int gui(HINSTANCE instance, const Search& search, const Path& initial, FilePicker picker = nullptr);
}
