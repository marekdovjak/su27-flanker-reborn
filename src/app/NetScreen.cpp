#include "app/NetScreen.h"

#include "app/Display.h"
#include "app/Files.h"
#include "app/Settings.h"
#include "data/FileLookup.h"
#include "data/Library.h"
#include "data/Palette.h"
#include "platform/Platform.h"
#include "platform/UdpSocket.h"

#include <array>
#include <span>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr std::string_view kFontName = "fint8x16.fnt";
constexpr std::string_view kLastHostName = "last-host.txt";
constexpr uint16_t kLeftShift = 0x2A;
constexpr uint16_t kRightShift = 0x36;

void log(const std::string& text)
{
    platform::log(text.c_str());
}

// The font's drawing form out of the game's FS.LBB.
bool loadScreenFont(const std::string& gameFolder, data::Font& font, std::vector<uint8_t>& drawing, std::string& error)
{
    std::vector<uint8_t> bytes;
    const std::string path = pathIn(gameFolder, data::kFsLibraryName);
    if (!readWholeFile(path, bytes, error))
    {
        return false;
    }
    data::Library library;
    const data::LibraryError opened = library.open(bytes);
    if (opened != data::LibraryError::None)
    {
        error = path + ": " + std::string(data::libraryErrorText(opened));
        return false;
    }
    for (uint16_t i = 0; i < library.count(); ++i)
    {
        const data::LibraryEntry entry = library.entry(i);
        if (entry.nameView() != kFontName)
        {
            continue;
        }
        std::vector<uint8_t> file(entry.size);
        data::FontError failed = data::FontError::NoHead;
        if (library.read(entry, file) == data::LibraryRead::Ok)
        {
            failed = font.open(file);
            if (failed == data::FontError::None)
            {
                drawing.resize(font.convertedSize());
                failed = font.convert(drawing);
            }
        }
        if (failed != data::FontError::None)
        {
            error = std::string(kFontName) + ": " + std::string(data::fontErrorText(failed));
        }
        return failed == data::FontError::None;
    }
    error = path + ": no " + std::string(kFontName);
    return false;
}

// This computer's address the others join: the first one the network reaches.
std::string ownAddressText()
{
    std::array<std::array<uint8_t, 4>, 16> own{};
    const size_t count = platform::ownAddresses(own);
    if (count == 0 || own[0][0] == 127)
    {
        return "(no network)";
    }
    std::string text;
    for (const uint8_t part : own[0])
    {
        text += (text.empty() ? "" : ".") + std::to_string(part);
    }
    return text;
}

std::string lastHost(const std::string& path)
{
    platform::InputFile there;
    if (path.empty() || !there.open(path.c_str()))
    {
        return {};
    }
    there.close();
    std::vector<uint8_t> bytes;
    std::string error;
    if (!readWholeFile(path, bytes, error))
    {
        return {};
    }
    std::string text;
    for (const uint8_t byte : bytes)
    {
        if (byte <= ' ')
        {
            break;
        }
        text += static_cast<char>(byte);
    }
    return NetMenu::isAddress(text) ? text : std::string();
}

void keepHost(const std::string& path, const std::string& address)
{
    const std::string line = address + "\n";
    std::string error;
    if (!path.empty() &&
        !writeWholeFile(path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(line.data()), line.size()),
                        error))
    {
        log("The host's address is not kept: " + error);
    }
}
} // namespace

bool showNetScreen(const Options& options, NetChoice& choice, std::string& address)
{
    std::string error;
    data::Font font;
    std::vector<uint8_t> drawing;
    if (!loadScreenFont(options.gameFolder, font, drawing, error))
    {
        log(error);
        return false;
    }
    platform::WindowSettings settings;
    settings.context = options.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
    settings.title = "Su-27 Flanker Reborn " REBORN_VERSION;
    settings.fullscreen = loadSettings(options).fullscreen;
    if (options.windowWidth != 0)
    {
        settings.width = options.windowWidth;
        settings.height = options.windowHeight;
    }
    Display display;
    if (!display.open(settings, true))
    {
        return false;
    }
    data::FramePalette palette{};
    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = data::systemColour(static_cast<uint8_t>(i));
    }
    display.presenter.setPalette(palette);

    std::string user;
    const std::string kept = userFolder(options, user) ? pathIn(user, kLastHostName) : std::string();
    NetMenu menu(lastHost(kept), ownAddressText(), *platform::sharedFolder() == 0);
    std::vector<uint8_t> picture(static_cast<size_t>(NetMenu::kWidth) * NetMenu::kHeight);
    bool shifts[2] = {false, false};
    while (!menu.choice())
    {
        int32_t width = 0;
        int32_t height = 0;
        display.window.pixelSize(width, height);
        platform::Event event;
        while (!menu.choice() && platform::pollEvent(event))
        {
            const bool down = event.type == platform::EventType::KeyDown;
            if (event.type == platform::EventType::Quit)
            {
                choice = NetChoice::Quit;
                return true;
            }
            if (down || event.type == platform::EventType::KeyUp)
            {
                if (event.scanCode == kLeftShift || event.scanCode == kRightShift)
                {
                    shifts[event.scanCode == kRightShift ? 1 : 0] = down;
                }
                else if (down)
                {
                    menu.key(event.scanCode, shifts[0] || shifts[1]);
                }
            }
            else if (event.type == platform::EventType::FingerDown ||
                     (event.type == platform::EventType::MouseDown && event.button == platform::MouseButton::Left))
            {
                const render::classic::PicturePlace place = render::classic::picturePlace(
                    width, height, NetMenu::kWidth, NetMenu::kHeight, render::classic::PictureFit::Fill);
                if (place.width > 0 && place.height > 0)
                {
                    menu.press((static_cast<int32_t>(event.x) - place.x) * NetMenu::kWidth / place.width,
                               (static_cast<int32_t>(event.y) - place.y) * NetMenu::kHeight / place.height);
                }
            }
        }
        menu.draw(picture, drawing, font.width(), font.height());
        display.presenter.setPicture(picture, NetMenu::kWidth, NetMenu::kHeight);
        display.presenter.draw(width, height, render::classic::PictureFit::Fill);
        display.window.swap();
    }
    choice = *menu.choice();
    address = menu.address();
    if (choice == NetChoice::Join)
    {
        keepHost(kept, address);
    }
    return true;
}

} // namespace reborn::app
