#include "CoSave.h"

namespace f4cf::game
{
    /**
     * Write the bytes as one record of the given type and version. False when F4SE refused it, as for a record over 4 GB.
     */
    bool CoSaveWriter::write(const std::uint32_t type, const std::uint32_t version, const std::span<const std::byte> data) const
    {
        if (data.size() > UINT32_MAX) {
            logger::error("Co-save record {:08X} not written: {} bytes is more than a record holds", type, data.size());
            return false;
        }
        return _serialization.WriteRecord(type, version, data.data(), static_cast<std::uint32_t>(data.size()));
    }

    /**
     * Write the text as one record, read back with CoSaveRecord::text.
     */
    bool CoSaveWriter::writeText(const std::uint32_t type, const std::uint32_t version, const std::string_view text) const
    {
        return write(type, version, std::as_bytes(std::span(text.data(), text.size())));
    }

    /**
     * The mod's next record in the save, in the order written, read whole; nullopt after the last. A record that can't be
     * read whole, as in a damaged co-save, is logged and ends the reading, so the rest are not read.
     */
    std::optional<CoSaveRecord> CoSaveReader::next() const
    {
        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::uint32_t length = 0;
        if (!_serialization.GetNextRecordInfo(type, version, length)) {
            return std::nullopt;
        }
        CoSaveRecord record{ .type = type, .version = version, .data = std::vector<std::byte>(length) };
        if (length > 0 && _serialization.ReadRecordData(record.data.data(), length) != length) {
            logger::warn("Co-save record {:08X} is shorter than its {} bytes: it and the records after it are not read", type, length);
            return std::nullopt;
        }
        return record;
    }

    /**
     * A form ID written in the saved session, under this session's load order, where its plugin may sit at another index;
     * nullopt when the plugin is no longer loaded.
     */
    std::optional<std::uint32_t> CoSaveReader::resolveFormID(const std::uint32_t formID) const
    {
        return _serialization.ResolveFormID(formID);
    }

    /**
     * An object handle written in the saved session, under this session's load order; nullopt when its plugin is gone.
     */
    std::optional<std::uint64_t> CoSaveReader::resolveHandle(const std::uint64_t handle) const
    {
        return _serialization.ResolveHandle(handle);
    }
}
