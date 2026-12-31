#include "app/FlightGraphics.h"

#include "app/Capture.h"
#include "app/ControlsFile.h"
#include "app/Files.h"
#include "app/FlightControls.h"
#include "app/FlightTouch.h"
#include "app/Settings.h"
#include "menu/ControlsPage.h"
#include "menu/Menu.h"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace reborn::app
{

namespace
{
using ui::Input;

constexpr size_t kMostShapes = 8192;
constexpr size_t kMostWords = 8192;
constexpr uint64_t kUntilMost = 30000; // ms a script waits for a text
// The page's least size, in points: a window lower than it gets smaller letters.
constexpr ui::Box kLeast{0.0f, 0.0f, 760.0f, 620.0f};
constexpr float kFilmHigh = 720.0f; // a filmed picture's height in points
} // namespace

struct FlightGraphics::Page
{
    std::vector<ui::Shape> shapes = std::vector<ui::Shape>(kMostShapes);
    std::vector<char> spoken = std::vector<char>(kMostWords);
    ui::Canvas canvas{shapes};
    ui::Ui ui{canvas, spoken};
    menu::SettingsPages pages;
    menu::ControlsPage controls;
    render::ui::UiPainter painter;
};

FlightGraphics::FlightGraphics(const Options& options, bool touch, bool waits) : options_(options), touch_(touch)
{
    flight_.waits = waits;
    pageTouch_ = touch;
}

FlightGraphics::~FlightGraphics() = default;

bool FlightGraphics::readScript()
{
    return options_.graphicsScript.empty() || readMenuScript(options_.graphicsScript, script_);
}

bool FlightGraphics::makeGl(const render::gl::Functions& gl)
{
    if (page_ == nullptr || page_->painter.made())
    {
        return true;
    }

    std::array<char, 1024> log{};

    if (!page_->painter.create(gl, log.data(), log.size()))
    {
        platform::log((std::string("The pages over the flight cannot be drawn: ") + log.data()).c_str());
        return false;
    }

    gl_ = &gl;

    return true;
}

void FlightGraphics::dropGl()
{
    if (page_ != nullptr)
    {
        page_->painter.destroy();
    }
}

bool FlightGraphics::open(const render::gl::Functions& gl, menu::SettingsPages::OverPage page)
{
    if (page_ == nullptr)
    {
        page_ = std::make_unique<Page>();
    }

    if (!makeGl(gl))
    {
        return false;
    }

    page_->pages.setDefaults(deviceDefaults());
    page_->pages.setSettings(loadFileSettings(options_));
    page_->pages.setControls(controls_ != nullptr ? &page_->controls : nullptr);

    if (controls_ != nullptr)
    {
        page_->controls.close();
        page_->controls.setControls(*controls_);
        page_->controls.setUsualAxes(axes_);
    }

    page_->pages.openOverFlight(page);
    input_ = {};

    platform::GamepadState pad;

    platform::gamepadState(pad);
    input_.startGamepad(pad);
    padBefore_ = pad.pressed;
    move_.reset();
    close_ = false;
    end_ = false;
    renderer_.reset();
    fullscreen_.reset();
    open_ = true;
    fresh_ = true;
    ++opened_;

    return true;
}

void FlightGraphics::close()
{
    if (!open_)
    {
        return;
    }

    Input input;

    input.kind = Input::Kind::Cancel; // what is held is let go
    feed(input);
    page_->controls.close();
    write();
    open_ = false;
}

void FlightGraphics::film(int32_t width, int32_t height, uint64_t us)
{
    if (!hand_.on())
    {
        filmWidth_ = width;
        filmHeight_ = height;
        hand_.start(static_cast<float>(width), static_cast<float>(height), static_cast<float>(height) / kFilmHigh);
    }

    hand_.step(us, made_);
}

bool FlightGraphics::scripted(platform::Event& event)
{
    if (made_.empty())
    {
        return false;
    }

    event = made_.front();
    made_.pop_front();

    return true;
}

bool FlightGraphics::showsControls() const
{
    return open_ && controls_ != nullptr && page_->pages.overPage() == menu::SettingsPages::OverPage::Controls;
}

bool FlightGraphics::asks() const
{
    return showsControls() && page_->controls.isOpen();
}

bool FlightGraphics::waitsForKey() const
{
    return showsControls() && page_->controls.waitsForKey();
}

void FlightGraphics::event(const platform::Event& event)
{
    if (waitsForKey() && (event.type == platform::EventType::KeyDown || event.type == platform::EventType::KeyUp))
    {
        input_.read(event, false); // it goes on knowing whether Shift is held
        page_->controls.key(event.scanCode, event.type == platform::EventType::KeyDown, event.repeat);

        return;
    }

    const std::optional<Input> input = input_.read(event, false);

    if (!input)
    {
        return;
    }

    if (input->kind == Input::Kind::Move)
    {
        move_ = input;
        return;
    }

    flushMove();
    feed(*input);
}

void FlightGraphics::flushMove()
{
    if (move_)
    {
        const Input input = *move_;

        move_.reset();
        feed(input);
    }
}

void FlightGraphics::gamepad(const platform::GamepadState& pad)
{
    if (showsControls() && page_->controls.waitsForDevice())
    {
        input_.startGamepad(pad); // what is pressed now is what the page waits for
        padBefore_ = pad.pressed;

        return;
    }

    const bool asked = asks();

    input_.gamepad(pad, platform::milliseconds(), [this](const Input& input) { feed(input); });

    // The button that opened the pause's menu ends it, from any of the pages.
    close_ = close_ || (!asked && (pad.pressed & ~padBefore_ & platform::GamepadState::kStart) != 0);
    padBefore_ = pad.pressed;
}

void FlightGraphics::setArea(const ui::Area& area, bool touch)
{
    area_ = area;
    pageTouch_ = touch;
    phone_ = touch && (area.height - area.top - area.bottom) / area.scale < menu::Menu::kPhoneHigh;
    page_->ui.setArea(area,
                      showsControls() ? menu::Menu::kLeast
                      : phone_        ? menu::Menu::kPhone
                                      : kLeast,
                      menu::Menu::kUsual);
}

void FlightGraphics::feed(const Input& input)
{
    using Answer = menu::SettingsPages::OverAnswer;
    ui::Ui& ui = page_->ui;
    menu::SettingsFacts facts;

    facts.touch = pageTouch_;
    facts.fullscreen = !platform::touchDevice(); // which is the whole display always

    const menu::SettingsPages::OverPage before = page_->pages.overPage();

    ui.begin(input, platform::milliseconds());

    const Answer answer = page_->pages.buildOverFlight(ui, facts, flight_, phone_);

    ui.end();
    fresh_ = fresh_ || page_->pages.overPage() != before;

    if (page_->controls.takeChanged())
    {
        controlsChanged_ = true;
        controlsKept_ = false;
        ++changes_;
    }

    end_ = end_ || answer == Answer::EndFlight;
    close_ = close_ || answer == Answer::Close || end_;

    if (answer == Answer::ShowModern)
    {
        renderer_ = data::RendererSetting::Modern;
    }

    for (const std::string_view name : page_->pages.takeChanged())
    {
        for (std::vector<std::string_view>* names : {&changed_, &kept_})
        {
            if (std::find(names->begin(), names->end(), name) == names->end())
            {
                names->push_back(name);
            }
        }

        if (name == "renderer")
        {
            renderer_ = page_->pages.settings().renderer;
        }

        if (name == "fullscreen")
        {
            fullscreen_ = page_->pages.settings().fullscreen;
        }

        ++changes_;
    }
}

void FlightGraphics::write()
{
    std::string error;

    if (!std::exchange(controlsKept_, true))
    {
        flight_.kept = keepControls(options_, page_->controls.controls(), error);

        if (!flight_.kept)
        {
            platform::log(("The controls are not kept: " + error).c_str());
        }
    }

    if (kept_.empty())
    {
        return;
    }

    flight_.kept = keepSettings(options_, page_->pages.settings(), kept_, error);

    if (!flight_.kept)
    {
        platform::log(("The settings are not kept: " + error).c_str());
    }

    kept_.clear();
}

// The devices as they are now for the table, and what its keys write.
void FlightGraphics::readDevices(std::span<const data::DeviceState> devices)
{
    if (!showsControls())
    {
        lettersRead_ = false;
        return;
    }

    if (!std::exchange(lettersRead_, true))
    {
        page_->controls.setLetters(keyLetters());
    }

    if (scriptedDevice_)
    {
        sweep_.give(*scriptedDevice_, platform::microseconds());
    }

    page_->controls.setDevices(scriptedDevice_ ? std::span<const data::DeviceState>(&*scriptedDevice_, 1) : devices);
}

bool FlightGraphics::refresh(const platform::Window& window, const menu::OverFlight& flight,
                             std::span<const data::DeviceState> devices, const Picture& picture)
{
    // The rows show the picture and the window as they are, whoever changed them.
    if (fresh_ || flight.renderer != flight_.renderer)
    {
        page_->pages.showRenderer(flight.renderer);
    }

    if (fresh_ || flight.fullscreen != flight_.fullscreen)
    {
        page_->pages.showFullscreen(flight.fullscreen);
    }

    const bool kept = flight_.kept;

    flight_ = flight;
    flight_.kept = kept;
    flight_.keyboard = !touch_;

    const scene::TouchArea touched = touchArea(window, options_.hiddenWindow);
    ui::Area area{static_cast<float>(touched.width), static_cast<float>(touched.height),
                  static_cast<float>(touched.scale), static_cast<float>(touched.left),
                  static_cast<float>(touched.top),   static_cast<float>(touched.right),
                  static_cast<float>(touched.bottom)};

    if (hand_.on())
    {
        area = {static_cast<float>(filmWidth_),
                static_cast<float>(filmHeight_),
                static_cast<float>(filmHeight_) / kFilmHigh,
                0.0f,
                0.0f,
                0.0f,
                0.0f};
    }

    setArea(area, touch_);
    readDevices(devices);
    flushMove();
    feed({});

    if (std::exchange(fresh_, false))
    {
        setArea(area, touch_); // the table's least size is another
        readDevices(devices);
        feed({}); // another page: the rows' heights and the rows are told by the build before
        feed({});
    }

    if (!script_.empty() && made_.empty() && !hand_.busy() && !close_ && platform::milliseconds() >= pausedTo_ &&
        !scriptStep(picture))
    {
        return false;
    }

    // Each setting changed is written at once, a slider's when it is let go.
    if (!page_->ui.holding())
    {
        write();
    }

    return true;
}

bool FlightGraphics::closeAsked()
{
    return std::exchange(close_, false);
}

bool FlightGraphics::endAsked()
{
    return std::exchange(end_, false);
}

std::optional<data::RendererSetting> FlightGraphics::rendererAsked()
{
    return std::exchange(renderer_, std::nullopt);
}

std::optional<bool> FlightGraphics::fullscreenAsked()
{
    return std::exchange(fullscreen_, std::nullopt);
}

bool FlightGraphics::takeChanges(data::ProgramSettings& settings)
{
    for (const std::string_view name : changed_)
    {
        data::takeProgramSetting(settings, page_->pages.settings(), name);
    }

    return !std::exchange(changed_, {}).empty();
}

bool FlightGraphics::takeControls(data::Controls& controls)
{
    if (!std::exchange(controlsChanged_, false))
    {
        return false;
    }

    controls = page_->controls.controls();

    return true;
}

void FlightGraphics::draw(int32_t width, int32_t height)
{
    if (open_)
    {
        page_->painter.draw(page_->canvas.shapes(), width, height);
        hand_.draw(page_->painter, width, height);
    }
}

std::string FlightGraphics::summary() const
{
    return opened_ == 0 ? std::string()
                        : "The pages over the flight: opened " + std::to_string(opened_) + " times, " +
                              std::to_string(changes_) + " changes";
}

// ---- the script

bool FlightGraphics::failed(const MenuScriptLine& line, const std::string& why) const
{
    platform::log((options_.graphicsScript + ": line " + std::to_string(line.number) + ": " + why + "\nThe page:\n" +
                   std::string(page_->ui.spoken()))
                      .c_str());

    return false;
}

// Its next line done, by events as the window's own; with all of them done the page is closed.
bool FlightGraphics::scriptStep(const Picture& picture)
{
    using What = MenuScriptLine::What;
    using Type = platform::EventType;

    if (scriptAt_ >= script_.size())
    {
        close_ = true;
        return true;
    }

    const MenuScriptLine& line = script_[scriptAt_];
    const bool has = page_->ui.spoken().find(line.text) != std::string_view::npos;

    if (line.what == What::Until && !has)
    {
        const uint64_t now = platform::milliseconds();

        untilFrom_ = untilFrom_ == 0 ? now : untilFrom_;

        return now - untilFrom_ < kUntilMost || failed(line, "the page never had \"" + line.text + "\"");
    }

    untilFrom_ = 0;
    ++scriptAt_;

    platform::Event event;

    switch (line.what)
    {
    case What::Until:
        return true;

    case What::Expect:
        return has || failed(line, "the page has not \"" + line.text + "\"");

    case What::Lacks:
        return !has || failed(line, "the page has \"" + line.text + "\"");

    case What::Pause:
        pausedTo_ = platform::milliseconds() + static_cast<uint64_t>(line.width);
        return true;

    case What::Shot:
        return shot(line, picture);

    case What::Tap:
    case What::Finger:
    {
        if (!elementPlace(line.text, page_->ui, event.x, event.y))
        {
            return failed(line, "nothing to press named " + line.text);
        }

        const bool finger = line.what == What::Finger;

        if (hand_.on())
        {
            hand_.click(event.x, event.y);
            return true;
        }

        event.button = platform::MouseButton::Left;

        for (const Type type :
             {Type::MouseMotion, finger ? Type::FingerDown : Type::MouseDown, finger ? Type::FingerUp : Type::MouseUp})
        {
            event.type = type;

            if (!finger || type != Type::MouseMotion)
            {
                made_.push_back(event);
            }
        }

        return true;
    }

    case What::Key:
    {
        const std::optional<PageInput::Place> key = PageInput::placeNamed(line.text);

        event.key = key ? key->key : platform::Key::Unknown;
        event.scanCode = key ? key->scan : data::keyPlaceOf(line.text);

        if (event.scanCode == 0)
        {
            return failed(line, "no key named " + line.text);
        }

        if (hand_.on())
        {
            hand_.label(keyLabel(line.text));
        }

        for (const Type type : {Type::KeyDown, Type::KeyUp})
        {
            event.type = type;
            made_.push_back(event);
        }

        return true;
    }

    case What::Device:
    {
        std::vector<DeviceEntry> entries;
        std::string wrong;

        if (!readDeviceScript(line.text, entries, wrong))
        {
            return failed(line, "no control of the script's joystick: " + wrong);
        }

        scriptedDevice_ = scriptedDevice(entries, 0);

        if (hand_.on())
        {
            scriptedDevice_->name = "Joystick"; // as a real one is shown
        }

        return true;
    }

    case What::Aim:
    case What::Stroke:
    case What::Wheel:
    case What::Label:
    case What::Note:
    case What::Pointer:
    {
        std::string why;

        return filmWord(line, hand_, page_->ui, why) || failed(line, why);
    }

    case What::Sweep:
        return (scriptedDevice_ && sweep_.begin(line.text, platform::microseconds())) ||
               failed(line, "sweep takes axis<n> <from %> <to %> <ms>, after a device");

    default:
        return failed(line, "no word of a script for the pages over a flight");
    }
}

// The flight's picture and the page over it at a size of its own, drawn off the window and written.
bool FlightGraphics::shot(const MenuScriptLine& line, const Picture& picture)
{
    namespace gl = render::gl;
    const gl::Functions& f = *gl_;
    gl::Target target;

    if (!gl::makeTarget(f, target, line.width, line.height, 4, true))
    {
        return failed(line, "the page cannot be drawn off the window");
    }

    const ui::Area area = area_;
    const bool touch = pageTouch_;

    setArea({static_cast<float>(line.width), static_cast<float>(line.height), line.scale, 0.0f, 0.0f, 0.0f, 0.0f},
            line.touch);
    feed({});
    feed({}); // the rows as high as the size has room for
    f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
    picture(line.width, line.height, target.depthBits, target.stencilBits);
    page_->painter.draw(page_->canvas.shapes(), line.width, line.height);
    gl::resolveTarget(f, target);

    std::vector<uint8_t> rgba(static_cast<size_t>(line.width) * static_cast<size_t>(line.height) * 4);

    f.pixelStorei(gl::kPackAlignment, 4);
    f.readPixels(0, 0, line.width, line.height, gl::kRgba, gl::kUnsignedByte, rgba.data());
    f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
    gl::deleteTarget(f, target);
    setArea(area, touch);
    feed({});
    feed({});

    std::string error;

    if (!writeWholeFile(line.text, bmpFromBottomUpRgba(rgba, line.width, line.height), error))
    {
        return failed(line, error);
    }

    platform::log(("Wrote " + line.text).c_str());

    return true;
}

} // namespace reborn::app
