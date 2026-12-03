#pragma once

#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace F4SE
{
    class SerializationInterface;
}

namespace f4cf::game
{
    /**
     * Four characters as one number, the way F4SE names a co-save and its records: coSaveTag("MYMD") is 'MYMD', the first
     * character in the highest byte.
     */
    consteval std::uint32_t coSaveTag(const char (&tag)[5])
    {
        return static_cast<std::uint32_t>(static_cast<unsigned char>(tag[0])) << 24 | static_cast<std::uint32_t>(static_cast<unsigned char>(tag[1])) << 16 |
               static_cast<std::uint32_t>(static_cast<unsigned char>(tag[2])) << 8 | static_cast<std::uint32_t>(static_cast<unsigned char>(tag[3]));
    }

    /**
     * One record of the mod's co-save, read whole: its type and version as written, and its bytes.
     */
    struct CoSaveRecord
    {
        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::vector<std::byte> data;

        /**
         * The bytes as text, as CoSaveWriter::writeText wrote them.
         */
        std::string_view text() const
        {
            return { reinterpret_cast<const char*>(data.data()), data.size() };
        }

        /**
         * The bytes as a value of T, as CoSaveWriter::writeValue wrote it; nullopt when the record is not T's size.
         */
        template <class T>
            requires std::is_trivially_copyable_v<T> && (!std::is_pointer_v<T>)
        std::optional<T> value() const
        {
            if (data.size() != sizeof(T)) {
                return std::nullopt;
            }
            T result;
            std::memcpy(&result, data.data(), sizeof(T));
            return result;
        }
    };

    /**
     * Writes the mod's records into its co-save, handed to ModBase::onCoSaveWrite inside the game's save.
     */
    class CoSaveWriter
    {
    public:
        explicit CoSaveWriter(const F4SE::SerializationInterface& serialization)
            : _serialization(serialization)
        {}

        bool write(std::uint32_t type, std::uint32_t version, std::span<const std::byte> data) const;
        bool writeText(std::uint32_t type, std::uint32_t version, std::string_view text) const;

        /**
         * A value's bytes as one record, read back with CoSaveRecord::value: plain data, never a pointer, which means
         * nothing in another session; a form is written by its form ID.
         */
        template <class T>
            requires std::is_trivially_copyable_v<T> && (!std::is_pointer_v<T>)
        bool writeValue(const std::uint32_t type, const std::uint32_t version, const T& value) const
        {
            return write(type, version, std::as_bytes(std::span(&value, 1)));
        }

    private:
        const F4SE::SerializationInterface& _serialization;
    };

    /**
     * Reads the records the mod wrote into a save's co-save, handed to ModBase::onCoSaveRead inside the save's load.
     */
    class CoSaveReader
    {
    public:
        explicit CoSaveReader(const F4SE::SerializationInterface& serialization)
            : _serialization(serialization)
        {}

        std::optional<CoSaveRecord> next() const;
        std::optional<std::uint32_t> resolveFormID(std::uint32_t formID) const;
        std::optional<std::uint64_t> resolveHandle(std::uint64_t handle) const;

    private:
        const F4SE::SerializationInterface& _serialization;
    };
}
