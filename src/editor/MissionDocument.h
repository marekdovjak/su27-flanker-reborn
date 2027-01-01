// A mission being edited (.claude/docs/mission-editor.md): its head, its texts and its records in their order, each
// record the bytes it has in the file; what is selected; and the history. Every change goes through a Command, which
// can be taken back and done again. Without a window: the same on every platform the editor runs on.
#pragma once

#include "core/Types.h"
#include "data/Mission.h"

#include <array>
#include <bit>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::editor
{

using ItemId = uint32_t; // of a record while the document is open, never used twice; 0: none

// A record of the mission. A flight group's bytes are FM15's: with its starting waypoint.
struct Item
{
    ItemId id = 0;
    int16_t type = 0;
    std::vector<uint8_t> body;

    bool is(data::MissionRecordType recordType) const
    {
        return type == static_cast<int16_t>(recordType);
    }

    // The body as the type's own record (not a flight group's).
    template <typename Record>
    Record as() const
    {
        std::array<uint8_t, sizeof(Record)> plain{};

        for (size_t i = 0; i < plain.size() && i < body.size(); ++i)
        {
            plain[i] = body[i];
        }

        return std::bit_cast<Record>(plain);
    }

    // Something with a place on the map: a group, a unit, a mark, a hit, a crater.
    bool hasPlace() const;
};

template <typename Record>
std::vector<uint8_t> bytesOf(const Record& record)
{
    const auto plain = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(record);

    return {plain.begin(), plain.end()};
}

// A flight group taken apart. The counts in `record` are those of `load` and `route` when it is put together.
struct Group
{
    data::FlightGroupRecord record{};
    std::vector<uint32_t> load; // the extra values: the weapons, a value a station (editor.md "The loads and the fuel")
    std::vector<data::WaypointRecord> route;
    uint16_t start = 1; // the starting waypoint
};

Group groupOf(const Item& item);
std::vector<uint8_t> bytesOf(const Group& group);

// What is selected: a whole item, or one point of a group's route.
struct Picked
{
    ItemId id = 0;
    int32_t point = -1; // -1: the whole item

    bool operator==(const Picked&) const = default;
};

using Selection = std::vector<Picked>;

enum class CommandKind : uint8_t
{
    Move,
    Add,
    Delete,
    Paste,
    ChangeGroup,
    ChangeWeapons,
    ChangeRoute,
    ChangeUnit,
    ChangeRecord,
    ChangeWeather,
    ChangeMission, // the head, the title, the briefing
};

class MissionDocument
{
public:
    static constexpr uint8_t kMaxGroupAircraft = 4; // the record's pilot bytes; the four after them are the fuel

    // An empty mission: noon, no records.
    void startNew();
    // A mission's file. A damaged one is refused with its reason (the document is then empty); one whose records run
    // past its end is opened to be looked at only.
    data::MissionError open(std::span<const uint8_t> file);

    bool readOnly() const
    {
        return readOnly_;
    }

    // The mission's file: the very bytes it was opened from or last saved as while nothing differs from them, else
    // written anew as FM15.
    std::vector<uint8_t> save() const;
    // The file was written with these bytes: the document is unchanged from here.
    void saved(std::vector<uint8_t> bytes);

    // Work left by a start that ended without asking: changed until it is saved.
    void neverSaved()
    {
        fileAt_ = kNowhere;
    }

    bool changed() const
    {
        return at_ != fileAt_;
    }

    // Behind the mission in its file lies something else (a longer track it was once saved over): kept while nothing
    // is changed, gone once a changed mission is saved.
    bool hasTail() const
    {
        return hasTail_;
    }

    bool losesTail() const
    {
        return hasTail_ && changed();
    }

    const data::MissionHeadRecord& head() const
    {
        return state_.head;
    }

    // In the game's letters (data::gameTextToUtf8).
    const std::string& title() const
    {
        return state_.title;
    }

    const std::string& briefing() const
    {
        return state_.briefing;
    }

    const std::vector<Item>& items() const
    {
        return state_.items;
    }

    const Item* find(ItemId id) const;

    const Selection& selection() const
    {
        return selection_;
    }

    bool isSelected(ItemId id, int32_t point = -1) const;
    // What is not in the mission is left out, and the same twice.
    void select(const Selection& picked);
    // Beside what is selected: added when nothing of it was, else taken away. What is selected is whole things then.
    void toggle(ItemId id);
    // Everything with a place on the map.
    void selectAll();
    // These things, each whole; beside those selected when `adds`.
    void selectThings(const std::vector<ItemId>& things, bool adds);

    bool canUndo() const
    {
        return at_ != 0;
    }

    bool canRedo() const
    {
        return at_ != history_.size();
    }

    // What undo() would take back, redo() do again.
    std::optional<CommandKind> undoKind() const;
    std::optional<CommandKind> redoKind() const;
    // The mission and the selection as they were before the last command; false: nothing to take back.
    bool undo();
    bool redo();

private:
    friend class Command;

    static constexpr size_t kNowhere = static_cast<size_t>(-1);

    struct State
    {
        data::MissionHeadRecord head{};
        std::string title;
        std::string briefing;
        std::vector<Item> items;
    };

    enum class ChangeKind : uint8_t
    {
        Head,
        Title,
        Briefing,
        Insert,
        Remove,
        Replace,
    };

    // One change and what takes it back: the bytes before and after.
    struct Change
    {
        ChangeKind kind = ChangeKind::Head;
        size_t index = 0; // of the item
        ItemId id = 0;
        int16_t type = 0;
        std::vector<uint8_t> before;
        std::vector<uint8_t> after;
    };

    struct Entry
    {
        CommandKind kind = CommandKind::Move;
        uint32_t joins = 0;
        std::vector<Change> changes;
        Selection selectedBefore;
        Selection selectedAfter;
    };

    void apply(const Change& change, bool forward);
    size_t indexOf(ItemId id) const;
    std::vector<uint8_t> write() const;

    State state_;
    Selection selection_;
    std::vector<Entry> history_;
    size_t at_ = 0;     // the commands done
    size_t fileAt_ = 0; // where in the history the file's bytes stand; kNowhere: not reachable any more
    std::vector<uint8_t> file_;
    bool hasTail_ = false;
    bool readOnly_ = false;
    ItemId nextId_ = 1;
};

// One command: its changes are made at once and go into the history together when it ends. A command that changes
// nothing leaves none. `joins`: a number of the caller's; commands one after another of the same kind and number, not
// 0, are one in the history (a drag). On a document that is read only nothing is done.
class Command
{
public:
    Command(MissionDocument& document, CommandKind kind, uint32_t joins = 0);
    ~Command();
    Command(const Command&) = delete;
    Command& operator=(const Command&) = delete;

    void setHead(const data::MissionHeadRecord& head);
    void setTitle(std::string_view title);
    void setBriefing(std::string_view briefing);
    // Before the item at `index` (the count: the last); 0 when the document is read only.
    ItemId insert(size_t index, int16_t type, std::vector<uint8_t> body);
    void replace(ItemId id, std::vector<uint8_t> body);
    void remove(ItemId id);
    void select(const Selection& picked);

private:
    using ChangeKind = MissionDocument::ChangeKind;
    using Change = MissionDocument::Change;
    void make(Change change);
    void setText(ChangeKind kind, const std::string& now, std::string_view text, size_t most);

    MissionDocument& document_;
    MissionDocument::Entry entry_;
};

} // namespace reborn::editor
