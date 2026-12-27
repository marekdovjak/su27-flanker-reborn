#include "menu/SharePage.h"

namespace reborn::menu
{

using data::ShareEnd;
using ui::Align;
using ui::Box;
using ui::ButtonKind;
using ui::ButtonLook;
using ui::Weight;

namespace
{
constexpr float kInside = 24.0f; // from the panel's edge
constexpr std::string_view kDot = "  \u00B7  ";

std::string_view kindName(data::MissionFileKind kind)
{
    return kind == data::MissionFileKind::Track ? "recording" : "mission";
}

// How it ended for the one who sends it.
Words<200> endWords(ShareEnd end, std::string_view who, data::MissionFileKind kind)
{
    Words<200> words;
    switch (end)
    {
    case ShareEnd::None:
        break;
    case ShareEnd::Kept:
        words.add(who).add(" kept it.");
        break;
    case ShareEnd::No:
        words.add(who).add(" said no.");
        break;
    case ShareEnd::NoAnswer:
        words.add("Nobody answered at ").add(who).add(".");
        break;
    case ShareEnd::Busy:
        words.add(who).add(" is busy with another file. Try again in a moment.");
        break;
    case ShareEnd::Stopped:
        words.add(who).add(" stopped it. Nothing was kept there.");
        break;
    case ShareEnd::NotSound:
        words.add(who).add(" could not read it as a ").add(kindName(kind)).add(". Nothing was kept there.");
        break;
    case ShareEnd::NotWritten:
        words.add(who).add(" could not write it. Is there room for it?");
        break;
    case ShareEnd::Broken:
        words.add("It did not arrive whole. Nothing was kept there; try again.");
        break;
    case ShareEnd::TooLarge:
        words.add("It is too large for ").add(who).add(".");
        break;
    case ShareEnd::GivenUp:
        words.add("Cancelled.");
        break;
    case ShareEnd::Gone:
        words.add(who).add(" does not answer any more. Is its menu still open?");
        break;
    }
    return words;
}
} // namespace

Words<16> fileSize(uint32_t bytes)
{
    Words<16> words;
    if (bytes < 1000000)
    {
        words.number(bytes < 1000 ? 1 : (bytes + 500) / 1000).add(" kB");
    }
    else
    {
        const uint32_t tenths = (bytes + 50000) / 100000;
        words.number(tenths / 10).add(".").number(tenths % 10).add(" MB");
    }
    return words;
}

void SharePage::open(const ShareFile& file)
{
    file_ = file;
    count_ = 0;
    first_ = true;
    opened_ = true;
    step_ = ShareStep::Nothing;
}

void SharePage::setDevices(std::span<const ShareDevice> devices, bool network)
{
    count_ = devices.size() < devices_.size() ? devices.size() : devices_.size();
    for (size_t i = 0; i < count_; ++i)
    {
        devices_[i] = devices[i];
    }
    network_ = network;
}

void SharePage::setStep(ShareStep step, std::string_view name, uint32_t percent, ShareEnd end)
{
    step_ = step;
    to_.clear();
    to_.add(name);
    percent_ = percent;
    end_ = end;
}

ShareAsk SharePage::build(ui::Ui& ui, const Frame& frame)
{
    if (frame.entered)
    {
        ui.focus(!frame.ways.empty() ? "system-share" : count_ != 0 ? "device-1" : "back");
    }
    if (first_ && count_ != 0)
    {
        if (frame.ways.empty())
        {
            ui.focus("device-1");
        }
        first_ = false;
    }
    const bool leave = ui.button("back", {frame.edge, frame.headTop, 110.0f, frame.headHigh}, "\u2039  BACK");
    ui.label(frame.edge + 136.0f, frame.headTop + 33.0f, "SHARE", 26.0f, Weight::Bold);

    const float room = ui.width() - 2.0f * frame.edge;
    const float wide = frame.phone || room < 760.0f ? room : 760.0f;
    const Box panel{frame.phone ? frame.edge : (ui.width() - wide) / 2.0f, frame.panelTop, wide,
                    ui.height() - frame.panelTop - frame.edge};
    ui.panel(panel);
    const float x = panel.x + kInside;
    const float inside = panel.w - 2.0f * kInside;
    const float title = panel.y + (frame.phone ? 32.0f : 44.0f);
    ui.label(x, title, file_.title.text(), frame.phone ? 22.0f : 26.0f, Weight::Bold, 1.0f, Align::Left, inside);
    Words<200> about;
    about.add(file_.kind == data::MissionFileKind::Track ? "Recording" : "Mission").add(kDot).add(file_.name.text());
    about.add(kDot).add(fileSize(file_.size).text());
    ui.label(x, title + (frame.phone ? 22.0f : 26.0f), about.text(), 15.0f, Weight::Regular, 0.75f, Align::Left,
             inside);

    const float high = frame.phone ? 52.0f : 60.0f; // of the row at the panel's foot
    const Box foot{x, panel.bottom() - (frame.phone ? 12.0f : 20.0f) - high, inside, high};
    float top = title + (frame.phone ? 36.0f : 50.0f);
    bool system = false;
    if (!frame.ways.empty())
    {
        ButtonLook look;
        look.kind = goes() ? ButtonKind::Dim : ButtonKind::Go;
        look.size = 18.0f;
        look.align = Align::Left;
        look.sub = frame.ways;
        systemBox_ = {x, top + 4.0f, inside, high};
        system = ui.button("system-share", systemBox_, "SHARE\u2026", look) || opened_;
        top = systemBox_.bottom() + (frame.phone ? 2.0f : 12.0f);
    }
    opened_ = false;
    ShareAsk ask = devices(ui, {x, top, inside, foot.y - 12.0f - top}, frame);
    ask = system ? ShareAsk::System : ask;
    const ShareAsk below = step(ui, foot);
    ask = below != ShareAsk::Nothing ? below : ask;
    return ui.back() || leave ? ShareAsk::Leave : ask;
}

ShareAsk SharePage::devices(ui::Ui& ui, const Box& box, const Frame& frame)
{
    if (count_ == 0)
    {
        // Alone on the page in its middle; under the system's button right below it, where the devices will be.
        const float middle = frame.ways.empty() ? box.y + box.h / 2.0f : box.y + 28.0f;
        ui.label(box.x, middle - 4.0f, network_ ? "Looking for devices on your network\u2026" : "No network", 18.0f,
                 Weight::Strong, 0.85f, Align::Left, box.w);
        ui.label(box.x, middle + 20.0f,
                 "The other device has to be on the same network, with this game\u2019s menu open.", 15.0f,
                 Weight::Regular, 0.7f, Align::Left, box.w);
        ui.label(box.x, middle + 40.0f, "There SETTINGS, GAME, \u201cTake shared missions\u201d has to be on.", 15.0f,
                 Weight::Regular, 0.7f, Align::Left, box.w);
        return ShareAsk::Nothing;
    }
    const float top = box.y + 24.0f;
    const float each = frame.phone ? 52.0f : 60.0f;
    const float gap = 8.0f;
    const size_t rows = static_cast<size_t>((box.bottom() - top + gap) / (each + gap));
    const size_t columns = count_ > rows ? 2 : 1;
    const float wide = columns == 1 ? box.w : (box.w - gap) / 2.0f;
    Words<64> words;
    words.add(frame.ways.empty() ? "Send it to" : "Or straight to a device on your network");
    if (count_ > rows * columns)
    {
        words.add("  (no room here for ").number(static_cast<uint32_t>(count_ - rows * columns)).add(" more)");
    }
    ui.label(box.x, box.y + 14.0f, words.text(), 15.0f, Weight::Regular, 0.7f);
    for (size_t i = 0; i < count_ && i < rows * columns; ++i)
    {
        ButtonLook look;
        look.kind = goes() ? ButtonKind::Dim : frame.ways.empty() ? ButtonKind::Go : ButtonKind::Plain;
        look.size = 18.0f;
        look.align = Align::Left;
        look.sub = devices_[i].address.text();
        Words<12> name;
        name.add("device-").number(static_cast<uint32_t>(i + 1));
        const Box row{box.x + static_cast<float>(i % columns) * (wide + gap),
                      top + static_cast<float>(i / columns) * (each + gap), wide, each};
        if (ui.button(name.text(), row, devices_[i].name.text(), look))
        {
            device_ = devices_[i];
            return ShareAsk::Send;
        }
    }
    return ShareAsk::Nothing;
}

ShareAsk SharePage::step(ui::Ui& ui, const Box& box)
{
    if (step_ == ShareStep::Nothing)
    {
        return ShareAsk::Nothing;
    }
    Words<200> words;
    switch (step_)
    {
    case ShareStep::Nothing:
        break;
    case ShareStep::Offered:
        words.add("Calling ").add(to_.text()).add("\u2026");
        break;
    case ShareStep::Asked:
        words.add("Waiting for a yes at ").add(to_.text()).add("\u2026");
        break;
    case ShareStep::Going:
        words.add("Sending to ").add(to_.text()).add("\u2026  ").number(percent_).add(" %");
        break;
    case ShareStep::Ended:
        words = endWords(end_, to_.text(), file_.kind);
        break;
    }
    const float cancel = goes() ? 130.0f : 0.0f;
    ui.label(box.x, box.y + box.h / 2.0f + 6.0f, words.text(), 18.0f, Weight::Strong, 1.0f, Align::Left,
             box.w - cancel - 12.0f);
    if (goes() && ui.button("cancel", {box.right() - cancel, box.y, cancel, box.h}, "CANCEL"))
    {
        return ShareAsk::Cancel;
    }
    return ShareAsk::Nothing;
}

// ---- the question

void ShareQuestion::ask(std::string_view from, std::string_view address, const ShareFile& file)
{
    state_ = State::Asked;
    entered_ = true;
    from_.clear();
    from_.add(from);
    address_.clear();
    address_.add(address);
    file_ = file;
    percent_ = 0;
    path_.clear();
}

void ShareQuestion::going(uint32_t percent)
{
    entered_ = entered_ || state_ != State::Going;
    state_ = State::Going;
    percent_ = percent;
}

void ShareQuestion::ended(ShareEnd end, std::string_view path)
{
    state_ = State::Ended;
    entered_ = true;
    end_ = end;
    path_.clear();
    path_.add(path);
}

ShareAsk ShareQuestion::build(ui::Ui& ui, bool shows)
{
    if (state_ == State::Closed)
    {
        return ShareAsk::Nothing;
    }
    const bool first = entered_;
    if (first)
    {
        since_ = ui.now();
        entered_ = false;
    }
    const bool held = ui.now() - since_ < kHeldBack;
    ui.canvas().box(ui.window(), ui::kInk.with(0.45f));
    const float wide = 640.0f;
    const float high = 300.0f;
    const Box box{(ui.width() - wide) / 2.0f, (ui.height() - high) / 2.0f, wide, high};
    ui.panel(box, 1.0f, 18.0f);
    const float x = box.x + 40.0f;
    const float inside = wide - 80.0f;
    const bool track = file_.kind == data::MissionFileKind::Track;
    const auto head = [&](std::string_view text)
    { ui.label(x, box.y + 54.0f, text, 26.0f, Weight::Bold, 1.0f, Align::Left, inside); };
    const auto line =
        [&](float y, std::string_view text, float size = 17.0f, Weight weight = Weight::Regular, float opacity = 0.85f)
    { ui.label(x, box.y + y, text, size, weight, opacity, Align::Left, inside); };
    // Two beside each other, or one alone.
    const auto button = [&](std::string_view name, int at, int of, std::string_view text, ButtonKind kind)
    {
        ButtonLook look;
        look.kind = held ? ButtonKind::Dim : kind;
        look.size = 20.0f;
        const float each = of == 1 ? inside : (inside - 16.0f) / 2.0f;
        return ui.button(name, {x + static_cast<float>(at) * (each + 16.0f), box.bottom() - 84.0f, each, 60.0f}, text,
                         look);
    };
    Words<200> words;
    switch (state_)
    {
    case State::Closed:
        break;
    case State::Asked:
    {
        if (first)
        {
            ui.focus("refuse"); // Enter pressed in haste keeps nothing
        }
        head(track ? "Keep this recording?" : "Keep this mission?");
        words.add(from_.text()).add(kDot).add(address_.text());
        line(86.0f, words.text());
        line(128.0f, file_.title.text(), 22.0f, Weight::Strong, 1.0f);
        words.clear();
        words.add(track ? "Recording" : "Mission").add(kDot).add(file_.name.text()).add(kDot);
        words.add(fileSize(file_.size).text());
        line(154.0f, words.text(), 15.0f, Weight::Regular, 0.75f);
        line(184.0f, "It goes among your own files. Nothing of yours is written over.", 15.0f, Weight::Regular, 0.75f);
        const bool yes = button("keep-shared", 1, 2, "KEEP IT", ButtonKind::Go);
        const bool no = button("refuse", 0, 2, "NO", ButtonKind::On);
        if ((ui.back() || no) && !held)
        {
            return ShareAsk::Refuse;
        }
        return yes ? ShareAsk::Keep : ShareAsk::Nothing;
    }
    case State::Going:
    {
        if (first)
        {
            ui.focus("stop-shared");
        }
        words.add("Getting it from ").add(from_.text()).add("\u2026");
        head(words.text());
        line(128.0f, file_.title.text(), 22.0f, Weight::Strong, 1.0f);
        words.clear();
        words.number(percent_).add(" % of ").add(fileSize(file_.size).text());
        line(154.0f, words.text());
        const bool stop = button("stop-shared", 0, 1, "STOP", ButtonKind::Plain);
        return (ui.back() || stop) && !held ? ShareAsk::Stop : ShareAsk::Nothing;
    }
    case State::Ended:
    {
        const bool kept = end_ == ShareEnd::Kept;
        if (first)
        {
            ui.focus(kept && shows ? "show-shared" : "close-shared");
        }
        head(kept ? "It is yours" : track ? "The recording was not kept" : "The mission was not kept");
        if (kept)
        {
            line(100.0f, file_.title.text(), 22.0f, Weight::Strong, 1.0f);
            words.add(track ? "Among your recordings as " : "Among your missions as ");
            words.add(path_.text().substr(path_.text().rfind('/') + 1));
            line(126.0f, words.text());
        }
        else
        {
            switch (end_)
            {
            case ShareEnd::NotSound:
                words.add("What came is no ")
                    .add(kindName(file_.kind))
                    .add(track ? " that can be played." : " that can be flown.");
                break;
            case ShareEnd::NotWritten:
                words.add("It cannot be written. Is there room for it?");
                break;
            case ShareEnd::Broken:
                words.add("It did not arrive whole.");
                break;
            case ShareEnd::GivenUp:
                words.add(from_.text()).add(" cancelled it.");
                break;
            case ShareEnd::NoAnswer:
                words.add("The question waited too long for an answer.");
                break;
            default:
                words.add(from_.text()).add(" does not answer any more.");
                break;
            }
            line(100.0f, words.text());
            line(126.0f, "Nothing was written.");
        }
        const bool two = kept && shows;
        const bool close = button("close-shared", two ? 1 : 0, two ? 2 : 1, "OK", ButtonKind::On);
        const bool show = two && button("show-shared", 0, 2, "SHOW IT", ButtonKind::Go);
        if ((ui.back() || close) && !held)
        {
            return ShareAsk::Close;
        }
        return show ? ShareAsk::Show : ShareAsk::Nothing;
    }
    }
    return ShareAsk::Nothing;
}

} // namespace reborn::menu
