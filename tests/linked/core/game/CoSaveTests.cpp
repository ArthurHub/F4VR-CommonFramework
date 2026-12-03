#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "core/game/CoSave.h"

using f4cf::game::CoSaveReader;
using f4cf::game::coSaveTag;
using f4cf::game::CoSaveWriter;

namespace
{
    struct StoredRecord
    {
        std::uint32_t type;
        std::uint32_t version;
        std::vector<std::byte> data;
    };

    /**
     * The co-save F4SE would keep, as the fake interface's functions write and read it: one at a time, as in the game.
     */
    struct FakeCoSave
    {
        std::vector<StoredRecord> records;
        // the record GetNextRecordInfo gave last, which ReadRecordData reads; F4SE moves on to the next record there,
        // whether the one before was read or not
        std::size_t current = SIZE_MAX;
        // the bytes of the record being read past which ReadRecordData stops, as in a damaged file
        std::size_t readLimit = SIZE_MAX;
    };

    FakeCoSave& coSave()
    {
        static FakeCoSave instance;
        return instance;
    }

    bool F4SEAPI fakeWriteRecord(const std::uint32_t type, const std::uint32_t version, const void* buffer, const std::uint32_t length)
    {
        const auto* bytes = static_cast<const std::byte*>(buffer);
        coSave().records.push_back({ type, version, std::vector(bytes, bytes + length) });
        return true;
    }

    bool F4SEAPI fakeGetNextRecordInfo(std::uint32_t* type, std::uint32_t* version, std::uint32_t* length)
    {
        auto& save = coSave();
        save.current = save.current == SIZE_MAX ? 0 : save.current + 1;
        if (save.current >= save.records.size()) {
            return false;
        }
        const auto& record = save.records[save.current];
        *type = record.type;
        *version = record.version;
        *length = static_cast<std::uint32_t>(record.data.size());
        return true;
    }

    std::uint32_t F4SEAPI fakeReadRecordData(void* buffer, const std::uint32_t length)
    {
        auto& save = coSave();
        const auto& record = save.records[save.current];
        const auto read = static_cast<std::uint32_t>(std::min<std::size_t>({ length, record.data.size(), save.readLimit }));
        std::memcpy(buffer, record.data.data(), read);
        return read;
    }

    // a plugin that sat at index 1 in the saved session is at 3 now; one at 2 is gone
    bool F4SEAPI fakeResolveFormID(const std::uint32_t formID, std::uint32_t* resolved)
    {
        const auto index = formID >> 24;
        if (index == 1) {
            *resolved = (formID & 0x00FFFFFF) | 0x03000000;
            return true;
        }
        return false;
    }

    /**
     * F4SE's serialization interface with the fake's functions, for a fresh co-save.
     */
    const F4SE::SerializationInterface& fakeSerialization()
    {
        coSave() = {};
        static const F4SE::detail::F4SESerializationInterface proxy{ .version = 1,
            .WriteRecord = &fakeWriteRecord,
            .GetNextRecordInfo = &fakeGetNextRecordInfo,
            .ReadRecordData = &fakeReadRecordData,
            .ResolveFormID = &fakeResolveFormID };
        return reinterpret_cast<const F4SE::SerializationInterface&>(proxy);
    }

    struct Favorite
    {
        std::uint32_t formID;
        std::int32_t slot;
    };
}

TEST_CASE("CoSave: a tag is its four characters, the first in the highest byte, as F4SE's 'PALM'")
{
    STATIC_REQUIRE(coSaveTag("PALM") == 0x50414C4D);
    STATIC_REQUIRE(coSaveTag("MYMD") == 0x4D594D44);
}

TEST_CASE("CoSave: records are read back in the order written, with their types, versions and bytes")
{
    const auto& serialization = fakeSerialization();
    const CoSaveWriter writer(serialization);
    REQUIRE(writer.writeText(coSaveTag("TEXT"), 2, "favorites 1\nslot 3"));
    REQUIRE(writer.writeValue(coSaveTag("FAVR"), 1, Favorite{ 0x01000ABC, 5 }));
    REQUIRE(writer.writeText(coSaveTag("NONE"), 1, ""));

    const CoSaveReader reader(serialization);
    const auto text = reader.next();
    REQUIRE(text);
    CHECK(text->type == coSaveTag("TEXT"));
    CHECK(text->version == 2);
    CHECK(text->text() == "favorites 1\nslot 3");

    const auto favorite = reader.next();
    REQUIRE(favorite);
    CHECK(favorite->type == coSaveTag("FAVR"));
    const auto value = favorite->value<Favorite>();
    REQUIRE(value);
    CHECK(value->formID == 0x01000ABC);
    CHECK(value->slot == 5);

    const auto empty = reader.next();
    REQUIRE(empty);
    CHECK(empty->data.empty());

    CHECK_FALSE(reader.next());
}

TEST_CASE("CoSave: a record of another size is not read as a value")
{
    const auto& serialization = fakeSerialization();
    REQUIRE(CoSaveWriter(serialization).writeValue(coSaveTag("SLOT"), 1, std::int32_t{ 7 }));

    const auto record = CoSaveReader(serialization).next();
    REQUIRE(record);
    CHECK_FALSE(record->value<Favorite>());
    CHECK(record->value<std::int32_t>() == 7);
}

TEST_CASE("CoSave: a record that can't be read whole ends the reading")
{
    const auto& serialization = fakeSerialization();
    const CoSaveWriter writer(serialization);
    REQUIRE(writer.writeText(coSaveTag("LONG"), 1, "twelve bytes"));
    REQUIRE(writer.writeText(coSaveTag("NEXT"), 1, "after"));
    coSave().readLimit = 4;

    CHECK_FALSE(CoSaveReader(serialization).next());
}

TEST_CASE("CoSave: a form ID is resolved under the load order of now, and is gone with its plugin")
{
    const CoSaveReader reader(fakeSerialization());
    CHECK(reader.resolveFormID(0x01000ABC) == 0x03000ABC);
    CHECK_FALSE(reader.resolveFormID(0x02000ABC));
}
