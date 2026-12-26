// The settings' file in the user's folder (app.md "The settings"): made, read apart from the command line's options,
// one setting written and the rest left as the player has it.
#include "app/Callsign.h"
#include "app/Files.h"
#include "app/Settings.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace app = reborn::app;
namespace data = reborn::data;

namespace
{
// A user's folder of this test's own, away when it ends.
struct User
{
    app::Options options;
    std::string path = "settings-tests/reborn.ini";

    User()
    {
        options.userFolder = "settings-tests";
        SDL_RemovePath(path.c_str());
    }
    ~User()
    {
        SDL_RemovePath(path.c_str());
        SDL_RemovePath("settings-tests");
    }
    User(const User&) = delete;
    User& operator=(const User&) = delete;

    std::string text() const
    {
        std::vector<uint8_t> bytes;
        std::string error;
        REQUIRE_MESSAGE(app::readWholeFile(path, bytes, error), error);
        return {bytes.begin(), bytes.end()};
    }
    void write(const std::string& text) const
    {
        std::string folder;
        REQUIRE(app::userFolder(options, folder));
        std::string error;
        REQUIRE_MESSAGE(app::writeWholeFile(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error),
                        error);
    }
};
} // namespace

TEST_CASE("settings: an option of one start is never written")
{
    User user;
    user.write("settings-version = 2\r\n# mine\r\nlook = flat\r\n");
    user.options.renderer = "classic";
    user.options.fullscreen = true;
    user.options.soundVolume = 10;
    CHECK(app::loadSettings(user.options).renderer == data::RendererSetting::Classic);
    CHECK(app::loadSettings(user.options).look == data::LookSetting::Flat);

    data::ProgramSettings settings = app::loadFileSettings(user.options);
    CHECK(settings.renderer == data::RendererSetting::Modern);
    CHECK_FALSE(settings.fullscreen);
    CHECK(settings.soundVolume == 100);
    settings.antialiasing = 8;
    std::string error;
    CHECK(app::keepSettings(user.options, settings, {"antialiasing", "renderer"}, error));
    CHECK(user.text() == "settings-version = 2\r\n# mine\r\nlook = flat\r\nantialiasing = 8\r\n");
}

TEST_CASE("settings: a missing file made, several settings at once, a name that is none")
{
    User user;
    data::ProgramSettings settings;
    settings.groundDistance = 16;
    settings.objectDistance = 4;
    settings.detail = 2;
    std::string error;
    CHECK(app::keepSettings(user.options, settings, {"ground-distance", "object-distance", "detail"}, error));
    CHECK(app::loadFileSettings(user.options) == settings);
    const std::string before = user.text();
    CHECK(before.find("\n# renderer = modern\n") != std::string::npos);
    CHECK_FALSE(app::keepSettings(user.options, {}, {"detail", "details"}, error));
    CHECK(error.find("details") != std::string::npos);
    CHECK(user.text() == before);
    CHECK(app::keepSettings(user.options, {}, {"ground-distance", "object-distance", "detail"}, error));
    CHECK(app::loadFileSettings(user.options) == data::ProgramSettings{});
}

TEST_CASE("settings: the callsign, an option of this start above the settings', else the game's own")
{
    data::ProgramSettings settings;
    CHECK(app::playerCallsign("", settings).empty()); // su27.ini's
    CHECK(app::playerCallsign("Guest", settings) == "Guest");
    REQUIRE(settings.setCallsign("Viper"));
    CHECK(app::playerCallsign("", settings) == "Viper");
    CHECK(app::playerCallsign("Guest", settings) == "Guest");

    // Kept in the file, then taken out of it again.
    User user;
    std::string error;
    REQUIRE_MESSAGE(app::keepSettings(user.options, settings, {"callsign"}, error), error);
    CHECK(user.text().find("\ncallsign = Viper\n") != std::string::npos);
    CHECK(app::loadSettings(user.options).callsignName() == "Viper");
    settings.callsign = {};
    REQUIRE_MESSAGE(app::keepSettings(user.options, settings, {"callsign"}, error), error);
    CHECK(user.text().find("\n# callsign =\n") != std::string::npos);
}
