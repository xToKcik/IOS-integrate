// C++20, iOS arm64 dylib: build-dependent values, one place only
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace off {

struct Entry {
    std::optional<std::uint64_t> rva;   // unset is not the same as 0
    std::string_view source_build;      // build the value was measured on
};

struct Named {
    std::string_view name;
    Entry entry;
};

// image name substring, from the image list in the log
inline constexpr std::string_view target_image = {};
// 0 disables the size check; fill from the log once known
inline constexpr std::uint64_t expected_image_size = 0;

inline constexpr std::array<Named, 1> all{{
    {"example_function", {std::nullopt, {}}},
}};

}  // namespace off
