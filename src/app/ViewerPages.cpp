#include "app/ViewerPages.h"

#include "app/Files.h"
#include "data/FileLookup.h"
#include "data/Font.h"
#include "data/Library.h"
#include "data/Pcx.h"
#include "data/Picture.h"
#include "data/TimeOfDay.h"
#include "sim/TimeOfDay.h"

#include <array>
#include <memory>
#include <optional>

namespace reborn::app
{
namespace
{
// The cells of the palette's page and the glyphs of a font's: 16 x 16 with a line of the grid between them.
constexpr int32_t kCellsAcross = 16;
constexpr int32_t kColourCell = 15;

struct OpenLibrary
{
    std::string_view fileName;
    std::vector<uint8_t> bytes;
    data::Library library;
};

bool endsWith(std::string_view text, std::string_view end)
{
    return text.size() >= end.size() && text.substr(text.size() - end.size()) == end;
}

char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// A page with its grid: every pixel the grid's index, the cells to be filled.
ViewerPage gridPage(int32_t cellWidth, int32_t cellHeight)
{
    ViewerPage page;

    page.width = kCellsAcross * (cellWidth + 1) + 1;
    page.height = kCellsAcross * (cellHeight + 1) + 1;
    page.indices.assign(static_cast<size_t>(page.width) * static_cast<size_t>(page.height), kGridIndex);

    return page;
}

void setPixel(ViewerPage& page, int32_t x, int32_t y, uint8_t index)
{
    page.indices[static_cast<size_t>(y) * static_cast<size_t>(page.width) + static_cast<size_t>(x)] = index;
}

ViewerPage palettePage(const data::GamePalette& palette)
{
    ViewerPage page = gridPage(kColourCell, kColourCell);

    page.name = "palette";
    page.description = "the frame's 256 colours, 16 a row: the system's 0..9 and 246..255, the game's 10..245 from "
                       "FSIM.LBB (170..245 the day's, as the file has them)";
    page.palette = palette.framePalette();

    for (int32_t index = 0; index < 256; ++index)
    {
        const int32_t left = (index % kCellsAcross) * (kColourCell + 1) + 1;
        const int32_t top = (index / kCellsAcross) * (kColourCell + 1) + 1;

        for (int32_t y = 0; y < kColourCell; ++y)
        {
            for (int32_t x = 0; x < kColourCell; ++x)
            {
                setPixel(page, left + x, top + y, static_cast<uint8_t>(index));
            }
        }
    }

    return page;
}

bool pcxPage(std::string_view name, std::string_view from, const std::vector<uint8_t>& file, ViewerPage& page,
             std::string& problem)
{
    data::PcxPicture picture;
    data::PcxError error = picture.open(file);
    std::vector<uint8_t> pixels;
    std::array<data::Rgb, 256> colours{};

    if (error == data::PcxError::None)
    {
        pixels.resize(static_cast<size_t>(picture.width()) * picture.height());
        error = picture.decode(pixels, colours);
    }

    if (error != data::PcxError::None)
    {
        problem = std::string(name) + ": " + std::string(data::pcxErrorText(error));
        return false;
    }

    page.name = name;
    page.description = std::string(from) + ": a PCX picture, " + std::to_string(picture.width()) + " x " +
                       std::to_string(picture.height()) + ", shown with its own colours at the frame's 10..245";
    page.width = picture.width();
    page.height = picture.height();
    page.indices.resize(pixels.size());

    for (size_t i = 0; i < pixels.size(); ++i)
    {
        page.indices[i] = data::pcxFrameIndex(pixels[i]);
    }

    page.palette = data::pcxFramePalette(colours);

    return true;
}

// The light a picture is mapped with again after its first mapping, as the original's frame shows it by day: the
// cockpit's pictures and the ADI's tape with the cockpit's light; none for the others.
std::optional<data::PictureLight> dayLight(std::string_view name)
{
    if (name.size() == 8 && lower(name[0]) == 's' && lower(name[1]) == 'w' && name[2] == '0' && name[3] >= '0' &&
        name[3] <= '7' && endsWith(name, ".IMG"))
    {
        return data::kCockpitDayLight;
    }

    if (name == "htan.img")
    {
        return data::kAdiTapeDayLight;
    }

    return std::nullopt;
}

bool imgPage(std::string_view name, std::string_view from, std::vector<uint8_t> file, const data::GamePalette& palette,
             const data::GamePalette& atNoon, ViewerPage& page, std::string& problem)
{
    data::Picture picture;
    const data::PictureError error = picture.open(file);

    if (error != data::PictureError::None)
    {
        problem = std::string(name) + ": " + std::string(data::pictureErrorText(error));
        return false;
    }

    // Mapped as the original maps a picture as it loads it (the first mapping: no kept colours), then the cockpit's
    // again with the cockpit's light by day.
    picture.remap(palette, {});

    const std::optional<data::PictureLight> light = dayLight(name);

    if (light)
    {
        picture.remap(palette, *light);
    }

    page.name = name;
    page.width = picture.width();
    page.height = picture.height();
    page.indices.assign(static_cast<size_t>(page.width) * static_cast<size_t>(page.height), kGapIndex);

    if (page.indices.empty() || !picture.expand(page.indices, {}))
    {
        problem = std::string(name) + ": no pixels";
        return false;
    }

    page.description = std::string(from) + ": a picture of form " + std::to_string(static_cast<int>(picture.form())) +
                       ", " + std::to_string(picture.width()) + " x " + std::to_string(picture.height()) +
                       ", hot spot " + std::to_string(picture.hotX()) + ", " + std::to_string(picture.hotY()) + ", " +
                       std::to_string(picture.colourCount()) + " colours mapped to the game's" +
                       (light ? " in the cockpit's light by day, the day's colours at noon" : "") +
                       (picture.form() == data::PictureForm::Runs ? "; its gaps black" : "");

    // The cockpit's kept colours lie among the day's colours: the frame shows them as the time of day has them.
    page.palette = light ? atNoon.framePalette() : palette.framePalette();

    return true;
}

bool fontPage(std::string_view name, std::string_view from, const std::vector<uint8_t>& file,
              const data::GamePalette& palette, ViewerPage& page, std::string& problem)
{
    data::Font font;
    data::FontError error = font.open(file);
    std::vector<uint8_t> drawing;

    if (error == data::FontError::None)
    {
        drawing.resize(font.convertedSize());
        error = font.convert(drawing);
    }

    if (error != data::FontError::None)
    {
        problem = std::string(name) + ": " + std::string(data::fontErrorText(error));
        return false;
    }

    ViewerPage sheet = gridPage(font.width(), font.height());

    sheet.name = name;
    sheet.description = std::string(from) + ": a font, " + std::to_string(font.width()) + " x " +
                        std::to_string(font.height()) + " glyphs (" +
                        (font.form() == data::FontForm::Rows ? "the older form" : "the drawing form") +
                        "), 256 of them 16 a row, as converted";
    sheet.palette = palette.framePalette();

    for (int32_t glyph = 0; glyph < 256; ++glyph)
    {
        const int32_t left = (glyph % kCellsAcross) * (font.width() + 1) + 1;
        const int32_t top = (glyph / kCellsAcross) * (font.height() + 1) + 1;

        for (int32_t y = 0; y < font.height(); ++y)
        {
            for (int32_t x = 0; x < font.width(); ++x)
            {
                const bool set = data::fontPixel(drawing, static_cast<uint8_t>(glyph), static_cast<uint32_t>(x),
                                                 static_cast<uint32_t>(y));

                setPixel(sheet, left + x, top + y, set ? kGlyphIndex : kGapIndex);
            }
        }
    }

    page = std::move(sheet);

    return true;
}
} // namespace

bool loadViewerPages(const std::string& gameFolder, ViewerPages& result, std::string& error)
{
    result = {};

    std::vector<uint8_t> fsim;

    if (!readWholeFile(pathIn(gameFolder, "FSIM.LBB"), fsim, error))
    {
        return false;
    }

    const std::optional<data::GamePalette> palette = data::readGamePalette(fsim);

    if (!palette)
    {
        error = pathIn(gameFolder, "FSIM.LBB") + ": the game's palette is not where SCE 1.5 has it";
        return false;
    }

    // The libraries stay where they are while they are open (Library keeps a view of their bytes).
    std::array<std::unique_ptr<OpenLibrary>, 4> libraries;
    const std::array<std::string_view, 4> names = {data::kMapLibraryName, data::kDemoMapLibraryName,
                                                   data::kFsLibraryName, data::kShapeLibraryName};

    for (size_t i = 0; i < names.size(); ++i)
    {
        libraries[i] = std::make_unique<OpenLibrary>();

        OpenLibrary& open = *libraries[i];

        open.fileName = names[i];

        const std::string path = pathIn(gameFolder, names[i]);

        if (!readWholeFile(path, open.bytes, error))
        {
            return false;
        }

        const data::LibraryError opened = open.library.open(open.bytes);

        if (opened != data::LibraryError::None)
        {
            error = path + ": " + std::string(data::libraryErrorText(opened));
            return false;
        }
    }

    // The slots as the original's loader has them in flight: the map's library and FS.LBB.
    data::FileLookup lookup;

    lookup.setSlot(data::FileLookup::kMapSlot, &libraries[0]->library);
    lookup.setSlot(data::FileLookup::kFsSlot, &libraries[2]->library);

    // A data file as the original finds it: in the libraries first, then in the game folder.
    auto readDataFile = [&](std::string_view name, std::vector<uint8_t>& bytes, std::string& from)
    {
        const data::FileLookup::Found found = lookup.find(name);

        if (found.library != nullptr)
        {
            bytes.resize(found.entry.size);

            const bool read = found.library->read(found.entry, bytes) == data::LibraryRead::Ok;

            for (const std::unique_ptr<OpenLibrary>& open : libraries)
            {
                from = &open->library == found.library ? std::string(open->fileName) : from;
            }

            if (!read)
            {
                result.problems.push_back(std::string(name) + ": damaged in " + from);
            }

            return read;
        }

        from = "the game folder";

        std::string problem;

        if (!readWholeFile(pathIn(gameFolder, name), bytes, problem))
        {
            result.problems.push_back(problem);
            return false;
        }

        return true;
    };

    result.pages.push_back(palettePage(*palette));

    // The day's colours at noon, as the time of day refreshed then has them (its keys in FS.LBB); FSIM.LBB's without.
    data::GamePalette atNoon = *palette;

    {
        const std::optional<data::TimeOfDayTables> timeOfDay = data::readTimeOfDayTables(fsim);
        const std::optional<data::TrigTableData> trig = data::readTrigTables(fsim);
        std::array<data::TimeKeyRecord, data::kTimeKeys> keys{};
        bool haveKeys = timeOfDay && trig;

        for (size_t i = 0; haveKeys && i < keys.size(); ++i)
        {
            std::vector<uint8_t> keyBytes;
            std::string keyFrom;
            const std::string_view keyName = data::timeKeyName(timeOfDay->keys[i]);
            const std::optional<data::TimeKeyRecord> key =
                readDataFile(keyName, keyBytes, keyFrom) ? data::readTimeKey(keyBytes) : std::nullopt;

            haveKeys = key.has_value();
            keys[i] = key ? *key : data::TimeKeyRecord{};
        }

        if (haveKeys)
        {
            atNoon = sim::paletteAt(*palette, *timeOfDay, keys.data(), *trig, sim::kNoonSteps);
        }
        else
        {
            result.problems.push_back("the time of day's keys: not had, the cockpit's pages in FSIM.LBB's colours");
        }
    }

    std::vector<uint8_t> bytes;
    std::string from;
    std::string problem;
    ViewerPage page;

    if (readDataFile("SU27.PCX", bytes, from))
    {
        if (pcxPage("SU27.PCX", from, bytes, page, problem))
        {
            result.pages.push_back(std::move(page));
        }
        else
        {
            result.problems.push_back(problem);
        }
    }

    for (int i = 0; i < 8; ++i)
    {
        const std::string name = "SW0" + std::to_string(i) + ".IMG";

        page = {};

        if (readDataFile(name, bytes, from))
        {
            if (imgPage(name, from, bytes, *palette, atNoon, page, problem))
            {
                result.pages.push_back(std::move(page));
            }
            else
            {
                result.problems.push_back(problem);
            }
        }
    }

    // The libraries' pictures, then their fonts, each read from its own library.
    for (const std::string_view extension : {std::string_view(".img"), std::string_view(".fnt")})
    {
        for (const std::unique_ptr<OpenLibrary>& open : libraries)
        {
            for (uint16_t i = 0; i < open->library.count(); ++i)
            {
                const data::LibraryEntry entry = open->library.entry(i);
                const std::string_view name = entry.nameView();

                if (!endsWith(name, extension))
                {
                    continue;
                }

                bytes.resize(entry.size);

                if (open->library.read(entry, bytes) != data::LibraryRead::Ok)
                {
                    result.problems.push_back(std::string(name) + ": damaged in " + std::string(open->fileName));
                    continue;
                }

                page = {};

                const bool made = extension == ".img"
                                      ? imgPage(name, open->fileName, bytes, *palette, atNoon, page, problem)
                                      : fontPage(name, open->fileName, bytes, *palette, page, problem);

                if (made)
                {
                    result.pages.push_back(std::move(page));
                }
                else
                {
                    result.problems.push_back(problem);
                }
            }
        }
    }

    return true;
}

int32_t findViewerPage(const std::vector<ViewerPage>& pages, std::string_view name)
{
    for (size_t i = 0; i < pages.size(); ++i)
    {
        const std::string& pageName = pages[i].name;
        bool same = pageName.size() == name.size();

        for (size_t c = 0; same && c < name.size(); ++c)
        {
            same = lower(pageName[c]) == lower(name[c]);
        }

        if (same)
        {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

} // namespace reborn::app
