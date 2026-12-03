#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>

#include "TestFiles.h"
#include "core/common/CommonUtils.h"
#include "core/common/TomlEditor.h"
#include "core/config/ConfigBase.h"
#include "core/modsconfig/ConfigPreviews.h"

using f4cf::modsconfig::ConfigPreviews;
using mods_config::api::Change;
using mods_config::api::Setting;
using mods_config::api::Value;
using mods_config::api::ValueType;
using test_files::readFile;
using test_files::TempFolder;
using test_files::writeFile;

namespace
{
    // the resource of the default config in this executable, see Resources.rc
    constexpr WORD DEFAULT_CONFIG_RESOURCE_ID = 101;

    constexpr auto USER_FILE = "[Main]\nfScale = 1.0\niMode = 0\n\n[Debug]\niVersion = 2\n";

    /**
     * A mod's config with two values of its own, as ConfigBaseTests.cpp has it.
     */
    class PreviewedConfig : public f4cf::ConfigBase
    {
    public:
        explicit PreviewedConfig(const std::string& configFilePath)
            : ConfigBase("F4CFTests", configFilePath, DEFAULT_CONFIG_RESOURCE_ID)
        {}

        using ConfigBase::loadConfigValues;

        float scale = 0;
        int mode = 0;

    protected:
        virtual void loadConfigInternal(const toml::table& config) override
        {
            scale = config["Main"]["fScale"].value_or(0.0f);
            mode = config["Main"]["iMode"].value_or(0);
        }
    };

    /**
     * Whether an owner has an override of a key of the config.
     */
    bool hasOverrideOf(const f4cf::ConfigBase& config, const std::string& owner, const std::string& key)
    {
        return std::ranges::any_of(config.getConfigOverrides(), [&](const f4cf::config::AppliedOverride& applied) {
            return applied.owner == owner && applied.key == key;
        });
    }
}

TEST_CASE("ConfigPreviews: a preview of a setting of the mod's config file overrides it until its discard, and a Save clears it")
{
    const TempFolder folder;
    const auto path = folder.file("TestMod.toml");
    writeFile(path, USER_FILE);
    PreviewedConfig config(path);
    REQUIRE(config.loadConfigValues());
    ConfigPreviews previews(config);

    // the menu names the file in its own case and separators
    auto filePath = f4cf::common::str_tolower(path);
    std::ranges::replace(filePath, '\\', '/');
    const Change scale{ .id = "fScale", .fileName = "config", .filePath = filePath, .path = { "Main", "fScale" }, .previous = 1.0f, .value = 2.5f };

    previews.onChange(scale);
    CHECK(config.scale == 2.5f);
    CHECK(hasOverrideOf(config, mods_config::api::modsConfigF4SEName(), "fScale"));
    CHECK(readFile(path) == USER_FILE);

    auto discard = scale;
    discard.discard = true;
    discard.value = 1.0f;
    previews.onChange(discard);
    CHECK(config.scale == 1.0f);
    CHECK_FALSE(config.hasConfigOverride("Main", "fScale"));

    SECTION("a setting of another file, and one of the game, is not previewed")
    {
        auto other = scale;
        other.filePath = folder.file("Other.toml");
        previews.onChange(other);
        auto global = scale;
        global.fileName = {};
        global.filePath = {};
        global.path = {};
        global.form = "MyMod.esp|800";
        previews.onChange(global);
        CHECK(config.scale == 1.0f);
        CHECK(config.getConfigOverrides().empty());
    }

    SECTION("a Save clears the overrides of what it wrote, and the file's values apply at once, with another owner's override kept")
    {
        previews.onChange(scale);
        REQUIRE(config.setConfigOverride("devbench", "Main", "iMode", 3));
        // Mods Config FO4 VR writes the file before it tells the Save
        f4cf::common::TomlEditor editor(readFile(path));
        REQUIRE(editor.set({ "Main", "fScale" }, 2.5f));
        writeFile(path, editor.text());

        previews.onSaved({ .settings = { scale }, .files = {}, .revision = 1 });
        CHECK(config.scale == 2.5f);
        CHECK(config.mode == 3);
        CHECK_FALSE(hasOverrideOf(config, mods_config::api::modsConfigF4SEName(), "fScale"));
        CHECK(hasOverrideOf(config, "devbench", "iMode"));
    }
}

TEST_CASE("ConfigPreviews: a change the mod handed over is recorded with no reload, so its values not handed over yet stay")
{
    const TempFolder folder;
    const auto path = folder.file("TestMod.toml");
    writeFile(path, USER_FILE);
    PreviewedConfig config(path);
    REQUIRE(config.loadConfigValues());
    ConfigPreviews previews(config);

    // the mod's own UI changed both values, and hands over the scale first
    config.scale = 2.5f;
    config.mode = 3;
    const Change scale{ .id = "fScale", .fileName = "config", .filePath = path, .path = { "Main", "fScale" }, .previous = 1.0f, .value = 2.5f, .handedOver = true };
    previews.onChange(scale);
    CHECK(config.mode == 3);
    CHECK(hasOverrideOf(config, mods_config::api::modsConfigF4SEName(), "fScale"));

    // a later load keeps the value handed over, and has the file's for the one that was not
    REQUIRE(config.loadConfigValues());
    CHECK(f4cf::common::fEqual(config.scale, 2.5f));
    CHECK(config.mode == 0);

    // the mod hands over the file's value, which comes back as a Discard: the override goes, with no reload either
    config.scale = 1.0f;
    config.mode = 3;
    auto discard = scale;
    discard.discard = true;
    discard.value = 1.0f;
    previews.onChange(discard);
    CHECK_FALSE(config.hasConfigOverride("Main", "fScale"));
    CHECK(config.mode == 3);
}

TEST_CASE("ConfigPreviews: every override of a setting of the mod's config file is told, the one in effect first, in the setting's type")
{
    const TempFolder folder;
    const auto path = folder.file("TestMod.toml");
    writeFile(path, USER_FILE);
    PreviewedConfig config(path);
    REQUIRE(config.loadConfigValues());
    ConfigPreviews previews(config);

    REQUIRE(config.setConfigOverride("OtherMod", "Main", "fScale", 2.0f));
    previews.onChange({ .id = "fScale", .fileName = "config", .filePath = path, .path = { "Main", "fScale" }, .previous = 1.0f, .value = 2.5f });
    REQUIRE(config.setConfigOverride("OtherMod", "Main", "iMode", 3));
    const Setting scale{ .id = "fScale", .valueType = ValueType::Float, .fileName = "config", .filePath = path, .path = { "Main", "fScale" } };

    // the menu's own preview is told too: the menu leaves it out
    const auto overrides = previews.overridesOf(scale);
    REQUIRE(overrides.size() == 2);
    CHECK(overrides[0].owner == mods_config::api::modsConfigF4SEName());
    CHECK(f4cf::common::fEqual(std::get<float>(overrides[0].value), 2.5f));
    CHECK(overrides[1].owner == "OtherMod");
    CHECK(f4cf::common::fEqual(std::get<float>(overrides[1].value), 2.0f));

    SECTION("an int, and a value not of the setting's type, which is its text")
    {
        auto mode = scale;
        mode.id = "iMode";
        mode.valueType = ValueType::Int;
        mode.path = { "Main", "iMode" };
        CHECK(previews.overridesOf(mode).front().value == Value(3));
        mode.valueType = ValueType::Bool;
        CHECK(previews.overridesOf(mode).front().value == Value(std::string("3")));
    }

    SECTION("none for a setting of another file, and one of the game")
    {
        auto other = scale;
        other.filePath = folder.file("Other.toml");
        CHECK(previews.overridesOf(other).empty());
        auto global = scale;
        global.filePath = {};
        global.path = {};
        global.form = "MyMod.esp|800";
        CHECK(previews.overridesOf(global).empty());
    }
}
