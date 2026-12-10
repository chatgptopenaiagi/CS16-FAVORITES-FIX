#pragma once
#include <string>
#include <string_view>

namespace csfix {
enum class Input { text, vdf };
struct Merge {
    std::string bytes;
    unsigned current{}, existing_duplicates{}, added{}, import_duplicates{}, favorites{}, history{}, donor_history{};
};
Merge merge(std::string_view target, std::string_view imported = {}, Input format = Input::text);
}
