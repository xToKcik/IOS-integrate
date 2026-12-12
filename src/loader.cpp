// C++20, iOS arm64 dylib: entry point, image listing, entry report
#include <mach-o/dyld.h>

#include <atomic>
#include <chrono>
#include <string_view>
#include <thread>

#include "ios_module.hpp"
#include "log.hpp"

namespace {

std::atomic<bool> g_started{false};

void list_images() {
    const std::uint32_t count = _dyld_image_count();
    log_line("images loaded: %u", count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const char* name = _dyld_get_image_name(i);
        log_line("  [%u] base=0x%llx slide=0x%llx %s", i,
                 static_cast<unsigned long long>(
                     reinterpret_cast<std::uintptr_t>(_dyld_get_image_header(i))),
                 static_cast<unsigned long long>(_dyld_get_image_vmaddr_slide(i)),
                 name ? name : "(null)");
    }
}

void report(const ImageInfo& img) {
    log_line("image: %s", img.path.c_str());
    log_line("  base=0x%llx slide=0x%llx size=0x%zx text_len=0x%zx",
             static_cast<unsigned long long>(img.base),
             static_cast<unsigned long long>(img.slide), img.image_size, img.text_len);
    for (const auto& item : off::all) {
        if (!item.entry.rva) {
            log_line("  %.*s: unset", static_cast<int>(item.name.size()), item.name.data());
            continue;
        }
        const auto addr = resolve(img, item.entry);
        if (addr) {
            log_line("  %.*s: 0x%llx (build %.*s)", static_cast<int>(item.name.size()),
                     item.name.data(), static_cast<unsigned long long>(*addr),
                     static_cast<int>(item.entry.source_build.size()),
                     item.entry.source_build.data());
        } else {
            log_line("  %.*s: rva outside image, rejected", static_cast<int>(item.name.size()),
                     item.name.data());
        }
    }
}

void bootstrap() {
    log_line("bootstrap: start");
    std::this_thread::sleep_for(std::chrono::seconds(3));  // let the app finish loading images
    list_images();

    if (off::target_image.empty()) {
        log_line("target_image unset: pick the game binary from the list above");
        return;
    }
    const auto img = find_image(off::target_image);
    if (!img) {
        log_line("target image not found, or size/arch check failed");
        return;
    }
    report(*img);
}

__attribute__((constructor)) void on_load() {
    if (g_started.exchange(true)) return;
    std::thread(bootstrap).detach();
}

}  // namespace
