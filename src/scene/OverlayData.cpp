#include "scene/OverlayData.h"

#include "data/FileLookup.h"
#include "data/Font.h"
#include "data/Picture.h"
#include "scene/Scene.h"

namespace reborn::scene
{

namespace
{
constexpr std::string_view kFsimName = "FSIM.LBB";
// The cockpit pictures' name's last digit with the rear-view mirrors (LoadCockpitFiles writes it).
constexpr char kMirrorsPictureDigit = '3';

// A copy of a data file as the original's loader finds it: in the libraries first, then in the game folder (its
// files' names upper case, as on the CD). Empty when it cannot be had or the host has no memory.
class Fetcher
{
public:
    Fetcher(sim::GameFiles& files, const sim::GameData& game, sim::FlightHost& host) : files_(files), host_(host)
    {
        lookup_.setSlot(data::FileLookup::kMapSlot, &game.mapLibrary);
        lookup_.setSlot(data::FileLookup::kFsSlot, &game.fsLibrary);
    }

    // A copy of a glyph FSIM.LBB holds itself; empty when it is damaged or the host has no memory.
    std::span<uint8_t> copyGlyph(std::span<const uint8_t> glyph)
    {
        const std::span<uint8_t> into = host_.memory(glyph.size());

        if (into.size() != glyph.size())
        {
            return {};
        }

        for (size_t i = 0; i < glyph.size(); ++i)
        {
            into[i] = glyph[i];
        }

        return into;
    }

    std::span<uint8_t> copy(std::string_view name)
    {
        const data::FileLookup::Found found = lookup_.find(name);

        if (found.library != nullptr)
        {
            const std::span<uint8_t> into = host_.memory(found.entry.size);

            if (into.size() != found.entry.size || found.library->read(found.entry, into) != data::LibraryRead::Ok)
            {
                return {};
            }

            return into;
        }

        std::array<char, data::OverlayText::kMaxText> upper{};
        const size_t length = name.size() < upper.size() ? name.size() : upper.size();

        for (size_t i = 0; i < length; ++i)
        {
            const char c = name[i];

            upper[i] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        }

        const std::span<const uint8_t> file = files_.file(std::string_view(upper.data(), length));

        if (file.empty())
        {
            return {};
        }

        const std::span<uint8_t> into = host_.memory(file.size());

        if (into.size() != file.size())
        {
            return {};
        }

        for (size_t i = 0; i < file.size(); ++i)
        {
            into[i] = file[i];
        }

        return into;
    }

    sim::FlightHost& host()
    {
        return host_;
    }

private:
    sim::GameFiles& files_;
    sim::FlightHost& host_;
    data::FileLookup lookup_;
};

// A font of the file name, converted into the host's memory.
OverlayDataError loadFont(Fetcher& fetcher, const data::OverlayText& name, std::span<const uint8_t>& out)
{
    const std::span<uint8_t> file = fetcher.copy(name.view());

    if (file.empty())
    {
        return OverlayDataError::NoFile;
    }

    data::Font font;

    if (font.open(file) != data::FontError::None)
    {
        return OverlayDataError::Font;
    }

    const std::span<uint8_t> drawing = fetcher.host().memory(font.convertedSize());

    if (drawing.size() != font.convertedSize())
    {
        return OverlayDataError::NoMemory;
    }

    if (font.convert(drawing) != data::FontError::None)
    {
        return OverlayDataError::Font;
    }

    out = drawing;

    return OverlayDataError::None;
}

// The symbol at a place of a file; empty when it is not whole there.
std::span<uint8_t> symbolIn(std::span<uint8_t> file, size_t at)
{
    if (at >= file.size())
    {
        return {};
    }

    const std::span<uint8_t> from = file.subspan(at);
    data::Symbol symbol;

    if (symbol.open(from) != data::SymbolError::None)
    {
        return {};
    }

    return from.first(symbol.size());
}
} // namespace

std::string_view overlayDataErrorText(OverlayDataError error)
{
    switch (error)
    {
    case OverlayDataError::None:
        return "no error";
    case OverlayDataError::Tables:
        return "FSIM.LBB holds not the 2D overlay's tables";
    case OverlayDataError::NoFile:
        return "a file of the 2D overlay cannot be had";
    case OverlayDataError::HudLayout:
        return "the HUD's layout is damaged";
    case OverlayDataError::Instruments:
        return "an instrument's glyphs are damaged";
    case OverlayDataError::Font:
        return "a font is damaged";
    case OverlayDataError::Picture:
        return "a cockpit picture is damaged";
    case OverlayDataError::NoMemory:
        return "no memory for the 2D overlay";
    }

    return "an unknown error";
}

OverlayDataError OverlayData::load(sim::GameFiles& files, const sim::GameData& game, sim::FlightHost& host,
                                   CockpitPictures& pictures, bool mirrors)
{
    loaded = false;
    file_ = kFsimName;

    const std::optional<data::OverlayTables> read = data::readOverlayTables(files.file(kFsimName));

    if (!read)
    {
        return OverlayDataError::Tables;
    }

    tables = *read;

    const std::optional<data::InstrumentTables> instrumentTables = data::readInstrumentTables(files.file(kFsimName));

    if (!instrumentTables)
    {
        return OverlayDataError::Tables;
    }

    instruments = *instrumentTables;
    screenAspect = game.views.screenAspect;

    Fetcher fetcher(files, game, host);

    file_ = data::kHudLayoutName;
    hudBytes = fetcher.copy(data::kHudLayoutName);

    if (hudBytes.empty())
    {
        return OverlayDataError::NoFile;
    }

    if (hud.open(hudBytes) != data::HudLayoutError::None)
    {
        return OverlayDataError::HudLayout;
    }

    file_ = data::kRangeRingsName;
    ringBytes = fetcher.copy(data::kRangeRingsName);

    if (ringBytes.empty())
    {
        return OverlayDataError::NoFile;
    }

    for (size_t i = 0; i < data::kRangeRings; ++i)
    {
        if (rangeRing(i).empty())
        {
            return OverlayDataError::HudLayout;
        }
    }

    file_ = data::kHelmetGlyphName;
    helmetGlyph = fetcher.copy(data::kHelmetGlyphName);

    if (helmetGlyph.empty())
    {
        return OverlayDataError::NoFile;
    }

    helmetGlyph = symbolIn(helmetGlyph, 0);

    if (helmetGlyph.empty())
    {
        return OverlayDataError::HudLayout;
    }

    // The instruments' glyphs: FSIM.LBB's own, then the files'.
    file_ = kFsimName;
    slipBall = symbolIn(fetcher.copyGlyph(instruments.slipBall), 0);
    attitudeSlipBall = symbolIn(fetcher.copyGlyph(instruments.attitudeSlipBall), 0);
    attitudeScale = symbolIn(fetcher.copyGlyph(instruments.attitudeScale), 0);

    if (slipBall.empty() || attitudeSlipBall.empty() || attitudeScale.empty())
    {
        return OverlayDataError::Instruments;
    }

    // The map's and the clock's glyphs (data::MapTables's).
    const auto copyAll = [&fetcher](std::span<const std::span<const uint8_t>> from, std::span<std::span<uint8_t>> into)
    {
        bool all = true;

        for (size_t i = 0; i < from.size() && i < into.size(); ++i)
        {
            into[i] = symbolIn(fetcher.copyGlyph(from[i]), 0);
            all = all && !into[i].empty();
        }

        return all;
    };

    if (!copyAll(game.map.symbols, mapSymbols) || !copyAll(game.map.aircraftSymbols, mapAircraftSymbols) ||
        !copyAll(game.map.digits, bigDigits))
    {
        return OverlayDataError::Tables;
    }

    const std::pair<const data::OverlayText*, std::span<uint8_t>*> glyphs[] = {
        {&instruments.compassGlyphName, &compassGlyph}, {&instruments.readoutsGlyphName, &readoutsGlyph}};

    for (const auto& [name, out] : glyphs)
    {
        file_ = name->view();

        const std::span<uint8_t> bytes = fetcher.copy(name->view());

        if (bytes.empty())
        {
            return OverlayDataError::NoFile;
        }

        *out = symbolIn(bytes, 0);

        if (out->empty())
        {
            return OverlayDataError::Instruments;
        }
    }

    file_ = instruments.hsiName.view();
    hsiBytes = fetcher.copy(instruments.hsiName.view());

    if (hsiBytes.empty())
    {
        return OverlayDataError::NoFile;
    }

    if (!hsi.open(hsiBytes))
    {
        return OverlayDataError::Instruments;
    }

    // The radar screen's glyphs (tv.dat): its offsets must all be in the file and name a symbol that reads.
    file_ = instruments.radarScreenGlyphName.view();
    screenBytes = fetcher.copy(instruments.radarScreenGlyphName.view());

    if (screenBytes.empty())
    {
        return OverlayDataError::NoFile;
    }

    if (screenBytes.size() < 2 * data::kRadarScreenGlyphs)
    {
        return OverlayDataError::Instruments;
    }

    for (size_t i = 0; i < data::kRadarScreenGlyphs; ++i)
    {
        if (screenGlyph(i).empty())
        {
            return OverlayDataError::Instruments;
        }
    }

    const std::pair<const data::OverlayText*, std::span<const uint8_t>*> fonts[] = {
        {&tables.font8x8Name, &font8x8}, {&tables.font8x16Name, &font8x16}, {&tables.statusFontName, &statusFont}};

    for (const auto& [name, out] : fonts)
    {
        file_ = name->view();

        const OverlayDataError error = loadFont(fetcher, *name, *out);

        if (error != OverlayDataError::None)
        {
            return error;
        }
    }

    // The cockpit's pictures: the name's two digits count up from the file's (sw00.img .. sw04.img); with the mirrors
    // its last digit from 3 (sw03.img .. sw07.img).
    data::OverlayText name = tables.cockpitPictureName;
    const size_t digits = name.length >= 6 ? 2u : 0u; // "swNN.img": the digits before ".img"

    if (mirrors && digits != 0)
    {
        name.bytes[name.length - 5] = kMirrorsPictureDigit;
    }

    for (size_t i = 0; i < kCockpitPictureCount; ++i)
    {
        file_ = tables.cockpitPictureName.view();

        const std::span<uint8_t> bytes = fetcher.copy(name.view());

        if (bytes.empty())
        {
            return OverlayDataError::NoFile;
        }

        data::Picture check;

        if (check.open(bytes) != data::PictureError::None || check.size() != bytes.size())
        {
            return OverlayDataError::Picture;
        }

        cockpitPicture[i] = pictures.count();

        if (pictures.add(game.palette, bytes, false) != data::PictureError::None)
        {
            return OverlayDataError::Picture;
        }

        if (digits != 0)
        {
            char& tens = name.bytes[name.length - 6];
            char& ones = name.bytes[name.length - 5];

            if (++ones > '9')
            {
                ones = '0';
                ++tens;
            }
        }
    }

    // The attitude ball's tape, in the same light with its own kept colour.
    file_ = instruments.attitudeTapeName.view();

    const std::span<uint8_t> tape = fetcher.copy(instruments.attitudeTapeName.view());

    if (tape.empty())
    {
        return OverlayDataError::NoFile;
    }

    attitudeTape = pictures.count();

    if (pictures.add(game.palette, tape, true) != data::PictureError::None)
    {
        return OverlayDataError::Picture;
    }

    file_ = {};
    loaded = true;

    return OverlayDataError::None;
}

std::span<uint8_t> OverlayData::glyph(uint16_t offset) const
{
    return offset < data::kHudOffsetBase ? std::span<uint8_t>() : symbolIn(hudBytes, offset - data::kHudOffsetBase);
}

std::span<uint8_t> OverlayData::hsiGlyph(uint16_t offset) const
{
    return offset < data::kHsiOffsetBase ? std::span<uint8_t>() : symbolIn(hsiBytes, offset - data::kHsiOffsetBase);
}

std::span<uint8_t> OverlayData::screenGlyph(size_t index) const
{
    if (index >= data::kRadarScreenGlyphs || 2 * index + 2 > screenBytes.size())
    {
        return {};
    }

    const uint32_t offset = static_cast<uint32_t>(screenBytes[2 * index] | screenBytes[2 * index + 1] << 8);

    return offset < data::kRadarScreenOffsetBase ? std::span<uint8_t>()
                                                 : symbolIn(screenBytes, offset - data::kRadarScreenOffsetBase);
}

std::span<uint8_t> OverlayData::rangeRing(size_t index) const
{
    if (2 * index + 2 > ringBytes.size())
    {
        return {};
    }

    const uint32_t offset = static_cast<uint32_t>(ringBytes[2 * index] | ringBytes[2 * index + 1] << 8);

    return offset < data::kHudOffsetBase ? std::span<uint8_t>() : symbolIn(ringBytes, offset - data::kHudOffsetBase);
}

std::span<const uint8_t> OverlayData::font(OverlayFont which) const
{
    switch (which)
    {
    case OverlayFont::Font8x8:
        return font8x8;
    case OverlayFont::Font8x16:
        return font8x16;
    case OverlayFont::Status:
        return statusFont;
    case OverlayFont::None:
        break;
    }

    return {};
}

} // namespace reborn::scene
