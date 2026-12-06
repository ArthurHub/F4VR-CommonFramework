#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

namespace f4cf::render::internal
{
    std::optional<std::span<const std::uint8_t>> mapFileForProcess(const std::filesystem::path& path);
}
