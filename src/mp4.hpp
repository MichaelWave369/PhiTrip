#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace trip::mp4 {
#ifdef _WIN32
inline constexpr bool supported=true;
#else
inline constexpr bool supported=false;
#endif
struct Result {
    std::filesystem::path path;
    std::string error;
};
// Reads only the owned, completed PhiTrip AVI. No in-place edits.
Result export_clip(const std::filesystem::path& avi,std::uint32_t count,std::uint64_t first_chunk);
}
