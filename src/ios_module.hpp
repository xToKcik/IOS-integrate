// C++20, iOS arm64 dylib (Mach-O): image resolver + pattern scanner
#pragma once
#include <mach-o/dyld.h>
#include <mach-o/loader.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "offsets.hpp"

struct ImageInfo {
    std::uintptr_t base = 0;
    std::intptr_t slide = 0;
    std::size_t image_size = 0;
    std::uintptr_t text_begin = 0;
    std::size_t text_len = 0;
    std::string path;
};

inline std::optional<ImageInfo> find_image(std::string_view needle) {
    if (needle.empty()) return std::nullopt;
    const std::uint32_t count = _dyld_image_count();
    for (std::uint32_t i = 0; i < count; ++i) {
        const char* name = _dyld_get_image_name(i);
        if (!name || std::string_view(name).find(needle) == std::string_view::npos) continue;

        auto* hdr = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(i));
        if (!hdr || hdr->magic != MH_MAGIC_64 || hdr->cputype != CPU_TYPE_ARM64) continue;

        ImageInfo info;
        info.base = reinterpret_cast<std::uintptr_t>(hdr);
        info.slide = _dyld_get_image_vmaddr_slide(i);
        info.path = name;

        const auto* cursor = reinterpret_cast<const std::uint8_t*>(hdr + 1);
        std::uint32_t consumed = 0;
        std::uint64_t highest = 0;
        for (std::uint32_t c = 0; c < hdr->ncmds; ++c) {
            if (consumed + sizeof(load_command) > hdr->sizeofcmds) break;
            auto* lc = reinterpret_cast<const load_command*>(cursor);
            if (lc->cmdsize < sizeof(load_command) || consumed + lc->cmdsize > hdr->sizeofcmds) break;

            if (lc->cmd == LC_SEGMENT_64 && lc->cmdsize >= sizeof(segment_command_64)) {
                auto* seg = reinterpret_cast<const segment_command_64*>(lc);
                const std::uint64_t end = seg->vmaddr + seg->vmsize;
                if (std::strncmp(seg->segname, "__PAGEZERO", 16) != 0 && end > highest) highest = end;
                if (std::strncmp(seg->segname, "__TEXT", 16) == 0) {
                    auto* sec = reinterpret_cast<const section_64*>(seg + 1);
                    const std::size_t room = (lc->cmdsize - sizeof(segment_command_64)) / sizeof(section_64);
                    for (std::uint32_t s = 0; s < seg->nsects && s < room; ++s) {
                        if (std::strncmp(sec[s].sectname, "__text", 16) == 0) {
                            info.text_begin = static_cast<std::uintptr_t>(sec[s].addr + info.slide);
                            info.text_len = static_cast<std::size_t>(sec[s].size);
                        }
                    }
                }
            }
            cursor += lc->cmdsize;
            consumed += lc->cmdsize;
        }

        const std::uint64_t first_vm = static_cast<std::uint64_t>(info.base) - static_cast<std::uint64_t>(info.slide);
        if (highest <= first_vm || info.text_begin == 0 || info.text_len == 0) continue;
        info.image_size = static_cast<std::size_t>(highest - first_vm);
        if (off::expected_image_size != 0 && info.image_size != off::expected_image_size) return std::nullopt;
        return info;
    }
    return std::nullopt;
}

inline std::optional<std::uintptr_t> resolve(const ImageInfo& img, const off::Entry& e) {
    if (!e.rva || *e.rva >= img.image_size) return std::nullopt;
    return img.base + static_cast<std::uintptr_t>(*e.rva);
}

struct PatByte {
    std::uint8_t value;
    bool wild;
};

inline std::optional<std::vector<PatByte>> parse_pattern(std::string_view text) {
    std::vector<PatByte> out;
    std::size_t i = 0;
    auto hex = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    while (i < text.size()) {
        if (text[i] == ' ') { ++i; continue; }
        if (text[i] == '?') {
            out.push_back({0, true});
            i += (i + 1 < text.size() && text[i + 1] == '?') ? 2 : 1;
        } else {
            if (i + 1 >= text.size()) return std::nullopt;
            const int hi = hex(text[i]), lo = hex(text[i + 1]);
            if (hi < 0 || lo < 0) return std::nullopt;
            out.push_back({static_cast<std::uint8_t>(hi * 16 + lo), false});
            i += 2;
        }
    }
    if (out.empty() || out.front().wild) return std::nullopt;
    return out;
}

// Returns the address only when the pattern matches exactly once in __text.
inline std::optional<std::uintptr_t> scan_unique(const ImageInfo& img, std::string_view pattern) {
    const auto pat = parse_pattern(pattern);
    if (!pat || pat->size() > img.text_len) return std::nullopt;
    const auto* data = reinterpret_cast<const std::uint8_t*>(img.text_begin);
    std::optional<std::uintptr_t> hit;
    for (std::size_t i = 0; i + pat->size() <= img.text_len; ++i) {
        std::size_t j = 0;
        while (j < pat->size() && ((*pat)[j].wild || data[i + j] == (*pat)[j].value)) ++j;
        if (j == pat->size()) {
            if (hit) return std::nullopt;
            hit = img.text_begin + i;
        }
    }
    return hit;
}
