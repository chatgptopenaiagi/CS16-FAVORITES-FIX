#include "favorites.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <new>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {
using View = std::string_view;
using Address = std::uint64_t;
constexpr unsigned max_bytes = 4 * 1024 * 1024;
constexpr unsigned max_list = 128 * 1024;
constexpr unsigned max_entries = 4096;
constexpr unsigned max_name = 64;
constexpr View separators = " \t\r\n";

enum Status { success, bad_argument, bad_vdf, bad_list, small_buffer, limit };
enum Field { name, address, lastplayed, app_id, gamedir, accountid, field_count };
constexpr std::array<View, field_count> keys = {
    "name", "address", "lastplayed", "appID", "gamedir", "accountid"
};

bool equal_key(View left, View right) {
    auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : int(c); };
    return left.size() == right.size() &&
        std::equal(left.begin(), left.end(), right.begin(),
                   [&](char a, char b) { return lower(a) == lower(b); });
}

bool decimal(View text, unsigned& value) {
    if (text.empty()) return false;
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

bool parse_address(View text, Address& value) {
    value = 0;
    for (char separator : std::string_view("...:")) {
        auto end = text.find(separator);
        unsigned octet;
        if (end == View::npos || !decimal(text.substr(0, end), octet) || octet > 255) return false;
        value = (value << 8) | octet;
        text.remove_prefix(end + 1);
    }
    unsigned port;
    if (!decimal(text, port) || port == 0 || port > 65535) return false;
    value = (value << 16) | port;
    return true;
}

bool clean_scalar(View text) {
    return std::none_of(text.begin(), text.end(), [](unsigned char c) { return c < 32 || c == 127; });
}

class Reader {
public:
    explicit Reader(View input) : rest(input) {}
    bool take(char punctuation) {
        trim();
        if (rest.empty() || rest.front() != punctuation) return false;
        rest.remove_prefix(1);
        return true;
    }
    bool quoted(View& value) {
        if (!take('"')) return false;
        auto end = rest.find('"');
        if (end == View::npos) return false;
        value = rest.substr(0, end);
        rest.remove_prefix(end + 1);
        return value.find('\0') == View::npos;
    }
    bool finished() { trim(); return rest.empty(); }

private:
    View rest;
    void trim() {
        auto pos = rest.find_first_not_of(separators);
        rest.remove_prefix(pos == View::npos ? rest.size() : pos);
    }
};

struct Record {
    // A default view has a null data pointer. An explicitly empty value has a
    // pointer into the source, so optional empty fields survive serialization.
    std::array<View, field_count> fields{};
    Address endpoint{};
};

bool read_record(Reader& reader, Record& record) {
    View key, value;
    unsigned number;
    if (!reader.quoted(key) || !decimal(key, number) || !reader.take('{')) return false;
    while (!reader.take('}')) {
        if (!reader.quoted(key) || !reader.quoted(value)) return false;
        auto it = std::find_if(keys.begin(), keys.end(), [&](View k) { return equal_key(k, key); });
        if (it == keys.end()) return false;
        auto field = static_cast<Field>(it - keys.begin());
        if (record.fields[field].data()) return false;
        if (field == name && value.size() > max_name) return false;
        if (field != name && !clean_scalar(value)) return false;
        if (field == address && !parse_address(value, record.endpoint)) return false;
        if ((field == lastplayed || field == app_id) && !decimal(value, number)) return false;
        record.fields[field] = value;
    }
    return std::all_of(record.fields.begin(), record.fields.begin() + gamedir,
                       [](View field) { return field.data() != nullptr; });
}

struct Document {
    std::vector<Record> favorites, history;
    std::set<Address> seen;
};

Status read_vdf(View input, Document& doc, unsigned* favorite_records = nullptr) {
    if (input.substr(0, 3) == "\xef\xbb\xbf") input.remove_prefix(3);
    Reader reader(input);
    View key;
    if (!reader.quoted(key) || !equal_key(key, "filters") || !reader.take('{')) return bad_vdf;
    bool found_favorites = false, found_history = false;
    while (!reader.take('}')) {
        if (!reader.quoted(key) || !reader.take('{')) return bad_vdf;
        bool favorites = equal_key(key, "favorites");
        if (!favorites && !equal_key(key, "history")) return bad_vdf;
        bool& found = favorites ? found_favorites : found_history;
        if (found) return bad_vdf;
        found = true;
        unsigned count = 0;
        while (!reader.take('}')) {
            if (++count > max_entries) return limit;
            Record record;
            if (!read_record(reader, record)) return bad_vdf;
            if (favorites) {
                if (doc.seen.insert(record.endpoint).second) doc.favorites.push_back(record);
            } else {
                doc.history.push_back(record);
            }
        }
        if (favorites && favorite_records) *favorite_records = count;
    }
    return found_favorites && found_history && reader.finished() ? success : bad_vdf;
}

Status add_servers(View list, Document& doc) {
    unsigned count = 0;
    for (auto start = list.find_first_not_of(separators); start != View::npos;
         start = list.find_first_not_of(separators)) {
        list.remove_prefix(start);
        View token = list.substr(0, list.find_first_of(separators));
        list.remove_prefix(token.size());
        Address endpoint;
        if (!parse_address(token, endpoint)) return bad_list;
        if (++count > max_entries) return limit;
        if (!doc.seen.insert(endpoint).second) continue;
        if (doc.favorites.size() >= max_entries) return limit;
        // A newly generated display name must itself be valid on the next read.
        if (token.size() > max_name) return bad_list;
        Record record;
        record.fields = {token, token, "0", "0", {}, {}};
        record.endpoint = endpoint;
        doc.favorites.push_back(record);
    }
    return success;
}

bool write_section(std::string& out, View title, const std::vector<Record>& records) {
    out += "\t\"";
    out += title;
    out += "\"\r\n\t{\r\n";
    for (std::size_t i = 0; i < records.size(); ++i) {
        out += "\t\t\"" + std::to_string(i) + "\"\r\n\t\t{\r\n";
        for (std::size_t field = 0; field < keys.size(); ++field) {
            View value = records[i].fields[field];
            if (!value.data()) continue;
            out += "\t\t\t\"";
            out += keys[field];
            out += "\"\t\"";
            out += value;
            out += "\"\r\n";
        }
        out += "\t\t}\r\n\r\n";
        if (out.size() > max_bytes) return false;
    }
    out += "\t}\r\n\r\n";
    return true;
}
} // namespace

CS_API unsigned CS_CALL cs16_abi_version(void) { return 1; }

CS_API int CS_CALL cs16_merge(const char* vdf, unsigned vdf_len,
    const char* servers, unsigned servers_len, char* output, unsigned cap,
    unsigned* written, unsigned* favorites, unsigned* history) {
    if (!written || !favorites || !history) return bad_argument;
    *written = *favorites = *history = 0;
    if (!vdf || (!servers && servers_len) || (!output && cap)) return bad_argument;
    if (vdf_len > max_bytes || servers_len > max_list) return limit;
    try {
        Document doc;
        Status status = read_vdf({vdf, vdf_len}, doc);
        if (status != success) return status;
        status = add_servers({servers ? servers : "", servers_len}, doc);
        if (status != success) return status;
        std::string result = "\"filters\"\r\n{\r\n";
        if (!write_section(result, "favorites", doc.favorites) ||
            !write_section(result, "history", doc.history)) return limit;
        result += "}\r\n";
        if (result.size() > max_bytes) return limit;
        *written = static_cast<unsigned>(result.size());
        *favorites = static_cast<unsigned>(doc.favorites.size());
        *history = static_cast<unsigned>(doc.history.size());
        if (output && cap < *written) return small_buffer;
        if (output) std::memcpy(output, result.data(), *written);
        return success;
    } catch (const std::bad_alloc&) {
        return limit;
    }
}

#ifdef CS16_INSTALLER
#include "installer/merge.h"
#include <stdexcept>

namespace csfix {
Merge merge(View target, View imported, Input format) {
    if (target.size() > max_bytes || imported.size() > (format == Input::text ? max_list : max_bytes))
        throw std::runtime_error("Input exceeds the supported size limit.");
    Document doc;
    Merge result;
    if (read_vdf(target, doc, &result.current) != success)
        throw std::runtime_error("Unsupported VDF structure, field, value or record count.");
    auto unique = static_cast<unsigned>(doc.favorites.size());
    result.existing_duplicates = result.current - unique;
    unsigned offered = 0;
    if (format == Input::vdf) {
        Document donor;
        if (read_vdf(imported, donor, &offered) != success)
            throw std::runtime_error("Import VDF failed schema validation.");
        result.donor_history = static_cast<unsigned>(donor.history.size());
        for (const Record& record : donor.favorites) {
            if (doc.seen.insert(record.endpoint).second) doc.favorites.push_back(record);
        }
    } else {
        bool in_token = false;
        for (char c : imported) {
            bool data = separators.find(c) == View::npos;
            if (data && !in_token) ++offered;
            in_token = data;
        }
        if (add_servers(imported, doc) != success)
            throw std::runtime_error("Invalid IPv4:port list or import limit exceeded.");
    }
    if (doc.favorites.size() > max_entries) throw std::runtime_error("Merged favorites exceed 4096 records.");
    result.favorites = static_cast<unsigned>(doc.favorites.size());
    result.history = static_cast<unsigned>(doc.history.size());
    result.added = result.favorites - unique;
    result.import_duplicates = offered - result.added;
    result.bytes = "\"filters\"\r\n{\r\n";
    if (!write_section(result.bytes, "favorites", doc.favorites) ||
        !write_section(result.bytes, "history", doc.history))
        throw std::runtime_error("Serialized VDF exceeds 4 MiB.");
    result.bytes += "}\r\n";
    unsigned size{}, favorites{}, history{};
    std::string check(result.bytes.size(), '\0');
    auto bytes = static_cast<unsigned>(check.size());
    if (cs16_merge(result.bytes.data(), bytes, nullptr, 0, check.data(), bytes, &size, &favorites, &history) ||
        size != bytes || favorites != result.favorites || history != result.history || check != result.bytes)
        throw std::runtime_error("Round-trip verification failed.");
    return result;
}
}
#endif
