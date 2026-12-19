#ifndef DANDELION_PLATFORM_SHADER_SOURCE_HPP
#define DANDELION_PLATFORM_SHADER_SOURCE_HPP

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>

namespace shader_source {

// Read the exact on-disk bytes, then normalize line endings for the GLSL compiler.
// Binary mode avoids the Windows CRT's CRLF translation during the sized read.
inline bool read(const std::filesystem::path& path, std::string& source)
{
    source.clear();
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error) || error)
        return false;

    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        return false;

    const std::streamoff size = file.tellg();
    if (size <= 0 ||
        static_cast<std::uintmax_t>(size) > source.max_size() ||
        size > (std::numeric_limits<std::streamsize>::max)())
        return false;

    std::string raw(static_cast<std::size_t>(size), '\0');
    file.seekg(0, std::ios::beg);
    if (!file.read(raw.data(), static_cast<std::streamsize>(size)))
        return false;

    // glShaderSource expects a NUL-terminated string; do not silently truncate it.
    if (raw.find('\0') != std::string::npos)
        return false;

    source.reserve(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\r') {
            if (i + 1 < raw.size() && raw[i + 1] == '\n')
                ++i;
            source.push_back('\n');
        } else {
            source.push_back(raw[i]);
        }
    }
    return true;
}

} // namespace shader_source

#endif // DANDELION_PLATFORM_SHADER_SOURCE_HPP
