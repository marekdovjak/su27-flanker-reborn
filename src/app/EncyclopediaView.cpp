#include "app/EncyclopediaView.h"

#include "app/Files.h"
#include "app/Flight.h"
#include "app/GameModels.h"
#include "data/EditorTables.h"
#include "menu/Encyclopedia.h"
#include "menu/Menu.h"
#include "render/model/ModelPicture.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <thread>
#include <vector>

namespace reborn::app
{

struct EncyclopediaView::Book
{
    std::vector<uint8_t> texts; // TECH.DAT, which the encyclopedia's texts lie in
    std::unique_ptr<GameModels> models;
    menu::Encyclopedia encyclopedia;
    std::string problem; // why there are no models
    std::string log;

    void read(const std::string& folder)
    {
        {
            FolderFiles files(folder);

            models = readGameModels(files, problem);
        }

        std::string error;

        if (!readWholeFile(pathIn(folder, "TECH.DAT"), texts, error))
        {
            texts.clear();
            log += "The encyclopedia has no texts: " + error + "\n";
        }

        std::vector<uint8_t> exe;
        const auto names = std::make_unique<data::EditorObjectTable>();

        error.clear();

        if (!readWholeFile(pathIn(folder, "SU27.EXE"), exe, error) || !data::readEditorObjects(exe, *names))
        {
            *names = {};
            log += "The encyclopedia has no names of objects: " + (error.empty() ? "another SU27.EXE" : error) + "\n";
        }

        std::array<bool, data::kObjectKinds> seen{};

        for (size_t kind = 1; kind < seen.size() && models != nullptr; ++kind)
        {
            const data::ModelShape* const shape = models->models.shape(static_cast<uint32_t>(kind));

            seen[kind] = shape != nullptr && shape->faceCount() > 0;
        }

        encyclopedia.make(texts, *names, seen);
        log += "The encyclopedia: " + std::to_string(encyclopedia.entries().size()) + " objects, " +
               std::to_string(encyclopedia.texts().count()) + " texts" +
               (problem.empty() ? "" : "; no models: " + problem);
    }
};

struct EncyclopediaView::Parts
{
    std::unique_ptr<Book> book;    // the one the menu has
    std::unique_ptr<Book> reading; // by the thread, until `read`
    std::thread thread;
    std::atomic<bool> read{false};
    uint64_t from = 0;
    render::model::ModelPicture picture;
    bool failed = false; // its programs cannot be made here

    std::map<uint64_t, std::array<float, 2>> fingers; // on the page, in points
    bool two = false;                                 // two of them turn it, until the last is lifted
    std::array<float, 2> middle{};
    float apart = 0.0f;

    void join()
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }

    // Where the two are now.
    void measure(std::array<float, 2>& at, float& between) const
    {
        const std::array<float, 2>& a = fingers.begin()->second;
        const std::array<float, 2>& b = std::next(fingers.begin())->second;

        at = {(a[0] + b[0]) / 2.0f, (a[1] + b[1]) / 2.0f};
        between = std::max(std::hypot(a[0] - b[0], a[1] - b[1]), 20.0f);
    }
};

EncyclopediaView::EncyclopediaView() : parts_(std::make_unique<Parts>()) {}

EncyclopediaView::~EncyclopediaView()
{
    parts_->join();
}

bool EncyclopediaView::ready() const
{
    return parts_->book != nullptr;
}

bool EncyclopediaView::refresh(const std::string& gameFolder, menu::Menu& menu)
{
    Parts& p = *parts_;

    if (p.book != nullptr)
    {
        return false;
    }

    if (p.reading == nullptr)
    {
        p.from = platform::milliseconds();
        p.reading = std::make_unique<Book>();
        p.read = false;

        p.thread = std::thread(
            [&p, gameFolder]()
            {
                p.reading->read(gameFolder);
                p.read = true;
            });

        return false;
    }

    if (!p.read)
    {
        return false;
    }

    p.join();
    p.book = std::move(p.reading);

    if (p.book->models != nullptr)
    {
        p.picture.setModels(p.book->models->models, p.book->models->tables,
                            p.book->models->noon.palette.framePalette());
    }

    menu.setEncyclopedia(&p.book->encyclopedia, p.book->problem);
    platform::log((p.book->log + ", read in " + std::to_string(platform::milliseconds() - p.from) + " ms").c_str());

    return true;
}

void EncyclopediaView::stop(menu::Menu& menu)
{
    Parts& p = *parts_;

    p.join();
    dropGl();
    menu.setEncyclopedia(nullptr, {});
    p.reading.reset();
    p.book.reset();
    p.failed = false;
    p.fingers.clear();
    p.two = false;
}

void EncyclopediaView::dropGl()
{
    parts_->picture.destroy();
}

void EncyclopediaView::draw(const render::gl::Functions& gl, const ui::Ui& ui, const menu::ModelShown& model,
                            int32_t width, int32_t height, int32_t stencilBits)
{
    Parts& p = *parts_;

    if (model.kind == 0 || p.book == nullptr || p.book->models == nullptr || p.failed)
    {
        return;
    }

    if (!p.picture.made())
    {
        std::array<char, 1024> log{};

        if (!p.picture.create(gl, log.data(), log.size()))
        {
            platform::log((std::string("The encyclopedia's models cannot be drawn: ") + log.data()).c_str());
            p.failed = true;

            return;
        }
    }

    const auto pixels = [&ui](const ui::Box& box)
    {
        render::model::PixelBox out;

        ui.toPixels(box.x, box.y, out.left, out.top);
        ui.toPixels(box.right(), box.bottom(), out.right, out.bottom);

        return out;
    };

    p.picture.draw(model.kind, {model.heading, model.pitch, model.nearer},
                   {width, height, pixels(model.fit), pixels(model.cut), stencilBits});
}

bool EncyclopediaView::event(const platform::Event& event, const ui::Ui& ui, menu::Menu& menu, bool& cancel)
{
    using Type = platform::EventType;
    Parts& p = *parts_;
    float left = 0.0f;
    float top = 0.0f;

    ui.toPixels(0.0f, 0.0f, left, top);

    const std::array<float, 2> at{(event.x - left) / ui.unit(), (event.y - top) / ui.unit()};

    switch (event.type)
    {
    case Type::FingerDown:
        p.fingers[event.finger] = at;

        if (!p.two && p.fingers.size() == 2)
        {
            const menu::ModelShown model = menu.model();

            p.two = model.kind != 0;

            for (const auto& [finger, place] : p.fingers)
            {
                p.two = p.two && model.cut.contains(place[0], place[1]);
            }

            cancel = p.two;
        }

        if (p.fingers.size() >= 2)
        {
            p.measure(p.middle, p.apart);
        }

        return p.two;

    case Type::FingerMotion:
        if (const auto finger = p.fingers.find(event.finger); finger != p.fingers.end())
        {
            finger->second = at;
        }

        if (p.two && p.fingers.size() >= 2)
        {
            const std::array<float, 2> middle = p.middle;
            const float apart = p.apart;

            p.measure(p.middle, p.apart);
            menu.turnModel(p.middle[0] - middle[0], p.middle[1] - middle[1], p.apart / apart);
        }

        return p.two;

    case Type::FingerUp:
    {
        const bool theirs = p.two;

        p.fingers.erase(event.finger);

        if (p.fingers.size() >= 2)
        {
            p.measure(p.middle, p.apart);
        }

        p.two = p.two && !p.fingers.empty();

        return theirs;
    }

    case Type::FocusLost:
        p.fingers.clear();
        p.two = false;

        return false;

    default:
        return false;
    }
}

} // namespace reborn::app
