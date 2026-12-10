#include "MappedFile.h"

#include <windows.h>

namespace f4cf::render::internal
{
    /**
     * A file's bytes, mapped read-only for the life of the process: nothing is read until a page is touched, and every
     * mod mapping the same file shares its pages. None when the file can't be opened or is empty. The view is never
     * unmapped, so the bytes outlive any font atlas holding a pointer into them; its handles close at once, as the view
     * keeps the mapping alive.
     */
    std::optional<std::span<const std::uint8_t>> mapFileForProcess(const std::filesystem::path& path)
    {
        const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            return std::nullopt;
        }

        LARGE_INTEGER size{};
        std::optional<std::span<const std::uint8_t>> bytes;
        if (GetFileSizeEx(file, &size) && size.QuadPart > 0) {
            if (const HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr)) {
                if (const void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0)) {
                    bytes = std::span(static_cast<const std::uint8_t*>(view), static_cast<std::size_t>(size.QuadPart));
                }
                CloseHandle(mapping);
            }
        }
        CloseHandle(file);
        return bytes;
    }
}
