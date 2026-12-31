// Sharing a mission or a recording (.claude/docs/sharing.md "The pages"): the page with the system's own window first
// and the devices found under it, one of them to get it, and how that goes; the question to the one who is sent
// something, and what came of it. Built of ui's elements; the network and the files are the application's. Portable.
#pragma once

#include "core/Types.h"
#include "data/SharedFile.h"
#include "menu/MissionList.h"
#include "menu/Words.h"
#include "ui/Ui.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::menu
{

// What the page or the question asks the application to do.
enum class ShareAsk : uint8_t
{
    Nothing,
    System, // the system's own window, at SharePage::systemBox()
    Send,   // to SharePage::device()
    Cancel, // what is being sent
    Leave,  // the page is left
    Keep,   // yes to the question
    Refuse, // no to it
    Stop,   // what comes after a yes
    Show,   // what was kept, in its list
    Close,  // what came of it was read
};

struct ShareDevice
{
    Words<48> name;
    Words<21> address; // tells two of one name apart
};

enum class ShareStep : uint8_t
{
    Nothing,
    Offered, // no word from the device yet
    Asked,   // the person there is being asked
    Going,
    Ended,
};

// "3 kB", "1.2 MB"
Words<16> fileSize(uint32_t bytes);

// A file told of: its kind, its title, its size.
struct ShareFile
{
    data::MissionFileKind kind = data::MissionFileKind::Mission;
    Words<data::MissionSummary::kMaxTitle> title;
    Words<128> name; // the file's
    uint32_t size = 0;
};

class SharePage
{
public:
    static constexpr size_t kMaxDevices = 16;

    // The page's frame, the menu's.
    struct Frame
    {
        float edge = 0.0f;
        float headTop = 0.0f;
        float headHigh = 0.0f;
        float panelTop = 0.0f;
        bool phone = false;
        bool entered = false;    // built the first time since it was opened
        std::string_view ways{}; // what the system's own window offers, in a few words; empty: this system has none
    };

    void open(const ShareFile& file);

    const ShareFile& file() const
    {
        return file_;
    }

    // `network`: there is one to look in.
    void setDevices(std::span<const ShareDevice> devices, bool network);
    // How it goes with the device of this name.
    void setStep(ShareStep step, std::string_view name, uint32_t percent, data::ShareEnd end);
    ShareAsk build(ui::Ui& ui, const Frame& frame);

    // Where the system's button is on the page: its window points there.
    const ui::Box& systemBox() const
    {
        return systemBox_;
    }

    // The device pressed last.
    const ShareDevice& device() const
    {
        return device_;
    }

    // Something is on its way.
    bool goes() const
    {
        return step_ != ShareStep::Nothing && step_ != ShareStep::Ended;
    }

private:
    ShareAsk devices(ui::Ui& ui, const ui::Box& box, const Frame& frame);
    ShareAsk step(ui::Ui& ui, const ui::Box& box);

    ShareFile file_;
    ui::Box systemBox_{};
    bool opened_ = false; // not built yet since open(): the system's window comes at once
    std::array<ShareDevice, kMaxDevices> devices_{};
    size_t count_ = 0;
    ShareDevice device_;
    bool network_ = false;
    bool first_ = false; // none was found yet since the page was opened: the first one gets the keys
    ShareStep step_ = ShareStep::Nothing;
    Words<48> to_;
    uint32_t percent_ = 0;
    data::ShareEnd end_ = data::ShareEnd::None;
};

// Over any page of the menu.
class ShareQuestion
{
public:
    // Its buttons do nothing for so long, so that a press meant for what was under it is no answer.
    static constexpr uint64_t kHeldBack = 700; // ms

    void ask(std::string_view from, std::string_view address, const ShareFile& file);
    // Files the system gave at once, one question for all: where they came from in a few words, those that can be kept
    // (one at least; of many the first kToldOf are told one by one), and a line about those that cannot, empty when
    // there is none.
    static constexpr size_t kToldOf = 3;
    void askGiven(std::string_view where, std::span<const ShareFile> files, std::string_view leftOut);
    // The one that came is there already, as this entry of the list: nothing is asked.
    void have(const ShareFile& file, MissionPlace place, std::string_view path);
    void going(uint32_t percent);
    // It is over after a yes: `path` where it was kept, within the player's folder.
    void ended(data::ShareEnd end, std::string_view path);
    // The same of files given at once: how many were written, the first one's path.
    void endedGiven(size_t written, std::string_view path);

    void close()
    {
        state_ = State::Closed;
    }

    bool isOpen() const
    {
        return state_ != State::Closed;
    }

    // Answered: it only says what came of it.
    bool isOver() const
    {
        return state_ == State::Ended || state_ == State::Had;
    }

    MissionPlace keptPlace() const
    {
        return place_;
    }

    std::string_view keptPath() const
    {
        return path_.text();
    }

    // `shows`: what was kept can be shown in its list from here.
    ShareAsk build(ui::Ui& ui, bool shows);

private:
    enum class State : uint8_t
    {
        Closed,
        Asked,
        Going,
        Ended,
        Had, // it was there already
    };
    // The parts of the box the build is made of.
    struct Page;
    ShareAsk askedOne(const Page& page);
    ShareAsk askedMany(const Page& page);
    ShareAsk goingOn(const Page& page);
    ShareAsk endedOne(const Page& page, bool shows);
    ShareAsk endedMany(const Page& page, bool shows);
    ShareAsk had(const Page& page, bool shows);
    ShareAsk answer(const Page& page, std::string_view yes);
    ShareAsk read(const Page& page, bool shows, std::string_view show);

    State state_ = State::Closed;
    bool entered_ = false; // built the first time in this state
    uint64_t since_ = 0;
    Words<48> from_;
    Words<21> address_;
    ShareFile file_;
    uint32_t percent_ = 0;
    data::ShareEnd end_ = data::ShareEnd::None;
    MissionPlace place_ = MissionPlace::Player;
    Words<MissionEntry::kMaxPath> path_;
    // Of files given at once.
    std::array<ShareFile, kToldOf> told_{};
    size_t missions_ = 0;
    size_t recordings_ = 0;
    size_t written_ = 0;
    Words<300> leftOut_;
};

} // namespace reborn::menu
