#include "editor/MissionDocument.h"

#include "data/MissionWriter.h"

#include <algorithm>
#include <utility>

namespace reborn::editor
{

namespace
{
constexpr uint32_t kNoon = 12 * 3600 * 16; // the clock's steps of 1/16 s
constexpr int32_t kMapHeight = 16000000;   // 1/32 m

class VectorSink final : public data::TraceSink
{
public:
    explicit VectorSink(std::vector<uint8_t>& out) : out_(out) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        out_.insert(out_.end(), bytes.begin(), bytes.end());
        return true;
    }

private:
    std::vector<uint8_t>& out_;
};

// The bytes of a route as the file has them.
std::vector<uint8_t> routeBytes(const std::vector<data::WaypointRecord>& route)
{
    std::vector<uint8_t> bytes;

    bytes.reserve(route.size() * sizeof(data::WaypointRecord));

    for (const data::WaypointRecord& point : route)
    {
        const std::vector<uint8_t> one = bytesOf(point);

        bytes.insert(bytes.end(), one.begin(), one.end());
    }

    return bytes;
}

std::vector<uint8_t> textBytes(std::string_view text)
{
    return {text.begin(), text.end()};
}

// Where a thing with a place stands (a group: its route's first point).
bool placeOf(const Item& item, int32_t& x, int32_t& z)
{
    switch (static_cast<data::MissionRecordType>(item.type))
    {
    case data::MissionRecordType::FlightGroup:
    {
        const Group group = groupOf(item);

        if (group.route.empty())
        {
            return false;
        }

        x = group.route.front().x;
        z = group.route.front().z;

        return true;
    }

    case data::MissionRecordType::Unit:
        x = item.as<data::UnitRecord>().x;
        z = item.as<data::UnitRecord>().z;

        return true;

    case data::MissionRecordType::TargetMark:
        x = item.as<data::TargetMarkRecord>().x;
        z = item.as<data::TargetMarkRecord>().z;

        return true;

    case data::MissionRecordType::MapHit:
        x = item.as<data::MapHitRecord>().x;
        z = item.as<data::MapHitRecord>().z;

        return true;

    case data::MissionRecordType::Crater:
        x = item.as<data::CraterRecord>().x;
        z = item.as<data::CraterRecord>().z;

        return true;

    case data::MissionRecordType::Failure:
    case data::MissionRecordType::Weather:
    case data::MissionRecordType::Callsign:
        break;
    }

    return false;
}
} // namespace

bool Item::hasPlace() const
{
    int32_t x = 0;
    int32_t z = 0;

    return is(data::MissionRecordType::FlightGroup) || placeOf(*this, x, z);
}

Group groupOf(const Item& item)
{
    data::MissionRecord record;

    record.type = item.type;
    record.body = item.body;
    record.readAs = data::MissionVersion::FM15;

    const data::MissionFlightGroup read = record.flightGroup();
    Group group;

    group.record = read.group;
    group.load.assign(read.extra.begin(), read.extra.begin() + read.group.extraCount);

    for (size_t i = 0; i < read.group.waypoints; ++i)
    {
        group.route.push_back(read.waypoint(i));
    }

    group.start = read.startWaypoint;

    return group;
}

std::vector<uint8_t> bytesOf(const Group& group)
{
    data::FlightGroupRecord record = group.record;

    record.extraCount = static_cast<uint8_t>(group.load.size());
    record.waypoints = static_cast<uint8_t>(group.route.size());

    std::vector<uint8_t> bytes = bytesOf(record);

    for (const uint32_t value : group.load)
    {
        const std::vector<uint8_t> one = bytesOf(value);

        bytes.insert(bytes.end(), one.begin(), one.end());
    }

    const std::vector<uint8_t> route = routeBytes(group.route);

    bytes.insert(bytes.end(), route.begin(), route.end());

    const std::vector<uint8_t> start = bytesOf(group.start);

    bytes.insert(bytes.end(), start.begin(), start.end());

    return bytes;
}

void MissionDocument::startNew()
{
    *this = MissionDocument();
    state_.head.clock = kNoon;
    state_.head.playerSide = 1;
    state_.head.maxSkill = 3;

    // The original's map 500 km above the ground (mission.md "The head", +0x14).
    const std::vector<uint8_t> height = bytesOf(kMapHeight);

    std::copy(height.begin(), height.end(), state_.head.unused15.begin() + 5);
    file_ = write();
}

data::MissionError MissionDocument::open(std::span<const uint8_t> file)
{
    *this = MissionDocument();
    file_.assign(file.begin(), file.end());

    data::Mission mission;

    // As played: an older file's groups then start at 1, as the original's editor gives them.
    const data::MissionError error = mission.open(file_, data::MissionStart::Play);

    if (error != data::MissionError::None)
    {
        *this = MissionDocument();
        return error;
    }

    state_.head = mission.head();
    state_.title = mission.title();
    state_.briefing = mission.briefing();

    data::MissionRecordCursor cursor = mission.records();
    data::MissionRecord record;

    while (cursor.next(record))
    {
        Item item;

        item.id = nextId_++;
        item.type = record.type;
        item.body.assign(record.body.begin(), record.body.end());

        if (item.is(data::MissionRecordType::FlightGroup) && record.readAs != data::MissionVersion::FM15)
        {
            const std::vector<uint8_t> start = bytesOf(uint16_t{1});

            item.body.insert(item.body.end(), start.begin(), start.end());
        }

        state_.items.push_back(std::move(item));
    }

    hasTail_ = !mission.afterRecords().empty();
    readOnly_ = mission.recordsEnd() == data::MissionRecordsEnd::PastEnd;

    return data::MissionError::None;
}

std::vector<uint8_t> MissionDocument::write() const
{
    std::vector<uint8_t> bytes;
    VectorSink sink(bytes);
    data::MissionWriter writer(sink);

    writer.begin(data::MissionVersion::FM15, state_.head, state_.title, state_.briefing);

    for (const Item& item : state_.items)
    {
        data::MissionRecord record;

        record.type = item.type;
        record.body = item.body;
        record.readAs = data::MissionVersion::FM15;
        writer.record(record);
    }

    writer.end();

    return bytes;
}

std::vector<uint8_t> MissionDocument::save() const
{
    return changed() ? write() : file_;
}

void MissionDocument::saved(std::vector<uint8_t> bytes)
{
    hasTail_ = losesTail() ? false : hasTail_;
    file_ = std::move(bytes);
    fileAt_ = at_;
}

size_t MissionDocument::indexOf(ItemId id) const
{
    for (size_t i = 0; i < state_.items.size(); ++i)
    {
        if (state_.items[i].id == id)
        {
            return i;
        }
    }

    return kNowhere;
}

const Item* MissionDocument::find(ItemId id) const
{
    const size_t index = indexOf(id);

    return index == kNowhere ? nullptr : &state_.items[index];
}

bool MissionDocument::isSelected(ItemId id, int32_t point) const
{
    return std::find(selection_.begin(), selection_.end(), Picked{id, point}) != selection_.end();
}

void MissionDocument::select(const Selection& picked)
{
    Selection kept;

    for (const Picked& one : picked)
    {
        const Item* item = find(one.id);
        const bool there =
            item != nullptr && (one.point < 0 || (item->is(data::MissionRecordType::FlightGroup) &&
                                                  one.point < item->as<data::FlightGroupRecord>().waypoints));

        if (there && std::find(kept.begin(), kept.end(), one) == kept.end())
        {
            kept.push_back(one);
        }
    }

    selection_ = std::move(kept);
}

void MissionDocument::toggle(Picked picked)
{
    Selection now = selection_;
    const auto at = std::find(now.begin(), now.end(), picked);

    if (at != now.end())
    {
        now.erase(at);
    }
    else
    {
        now.push_back(picked);
    }

    select(now);
}

void MissionDocument::selectAll()
{
    selection_.clear();

    for (const Item& item : state_.items)
    {
        if (item.hasPlace())
        {
            selection_.push_back({item.id});
        }
    }
}

void MissionDocument::selectBox(int32_t x0, int32_t z0, int32_t x1, int32_t z1, bool adds)
{
    Selection now = adds ? selection_ : Selection();

    for (const Item& item : state_.items)
    {
        int32_t x = 0;
        int32_t z = 0;

        if (placeOf(item, x, z) && x >= std::min(x0, x1) && x <= std::max(x0, x1) && z >= std::min(z0, z1) &&
            z <= std::max(z0, z1))
        {
            now.push_back({item.id});
        }
    }

    select(now);
}

std::optional<CommandKind> MissionDocument::undoKind() const
{
    return canUndo() ? std::optional(history_[at_ - 1].kind) : std::nullopt;
}

std::optional<CommandKind> MissionDocument::redoKind() const
{
    return canRedo() ? std::optional(history_[at_].kind) : std::nullopt;
}

void MissionDocument::apply(const Change& change, bool forward)
{
    const std::vector<uint8_t>& bytes = forward ? change.after : change.before;
    const auto place = state_.items.begin() + static_cast<std::ptrdiff_t>(std::min(change.index, state_.items.size()));

    switch (change.kind)
    {
    case ChangeKind::Head:
    {
        std::array<uint8_t, sizeof(data::MissionHeadRecord)> plain{};

        std::copy_n(bytes.begin(), plain.size(), plain.begin());
        state_.head = std::bit_cast<data::MissionHeadRecord>(plain);

        break;
    }

    case ChangeKind::Title:
        state_.title.assign(bytes.begin(), bytes.end());
        break;

    case ChangeKind::Briefing:
        state_.briefing.assign(bytes.begin(), bytes.end());
        break;

    case ChangeKind::Replace:
        place->body = bytes;
        break;

    case ChangeKind::Insert:
    case ChangeKind::Remove:
        if ((change.kind == ChangeKind::Insert) == forward)
        {
            state_.items.insert(place, Item{change.id, change.type, bytes});
        }
        else
        {
            state_.items.erase(place);
        }

        break;
    }
}

bool MissionDocument::undo()
{
    if (!canUndo())
    {
        return false;
    }

    const Entry& entry = history_[--at_];

    for (size_t i = entry.changes.size(); i-- > 0;)
    {
        apply(entry.changes[i], false);
    }

    select(entry.selectedBefore);

    return true;
}

bool MissionDocument::redo()
{
    if (!canRedo())
    {
        return false;
    }

    const Entry& entry = history_[at_++];

    for (const Change& change : entry.changes)
    {
        apply(change, true);
    }

    select(entry.selectedAfter);

    return true;
}

Command::Command(MissionDocument& document, CommandKind kind, uint32_t joins) : document_(document)
{
    entry_.kind = kind;
    entry_.joins = joins;
    entry_.selectedBefore = document.selection_;
}

Command::~Command()
{
    if (entry_.changes.empty())
    {
        return;
    }

    MissionDocument& document = document_;

    // A selection may name what a change took away.
    document.select(Selection(document.selection_));
    entry_.selectedAfter = document.selection_;

    // What was taken back is gone, the file's own place with it when it lay there.
    if (document.fileAt_ != MissionDocument::kNowhere && document.fileAt_ > document.at_)
    {
        document.fileAt_ = MissionDocument::kNowhere;
    }

    const bool taken = document.canRedo();

    document.history_.resize(document.at_);

    MissionDocument::Entry* last = document.history_.empty() ? nullptr : &document.history_.back();

    if (last != nullptr && !taken && entry_.joins != 0 && last->joins == entry_.joins && last->kind == entry_.kind &&
        document.fileAt_ != document.at_)
    {
        for (Change& change : entry_.changes)
        {
            // The same item changed again: from its first bytes to its last.
            const auto same = std::find_if(
                last->changes.begin(), last->changes.end(), [&change](const Change& other)
                { return change.kind == ChangeKind::Replace && other.kind == change.kind && other.id == change.id; });

            if (same != last->changes.end())
            {
                same->after = std::move(change.after);
            }
            else
            {
                last->changes.push_back(std::move(change));
            }
        }

        last->selectedAfter = std::move(entry_.selectedAfter);

        return;
    }

    document.history_.push_back(std::move(entry_));
    document.at_ = document.history_.size();
}

void Command::make(Change change)
{
    if (document_.readOnly_)
    {
        return;
    }

    document_.apply(change, true);
    entry_.changes.push_back(std::move(change));
}

void Command::setHead(const data::MissionHeadRecord& head)
{
    Change change;

    change.kind = ChangeKind::Head;
    change.before = bytesOf(document_.state_.head);
    change.after = bytesOf(head);

    if (change.before != change.after)
    {
        make(std::move(change));
    }
}

void Command::setText(ChangeKind kind, const std::string& now, std::string_view text, size_t most)
{
    // As the original keeps it: to the first 0 byte, no longer than it reads.
    text = text.substr(0, std::min(most, text.find('\0')));

    if (text == now)
    {
        return;
    }

    Change change;

    change.kind = kind;
    change.before = textBytes(now);
    change.after = textBytes(text);
    make(std::move(change));
}

void Command::setTitle(std::string_view title)
{
    setText(ChangeKind::Title, document_.state_.title, title, data::Mission::kMaxTitle);
}

void Command::setBriefing(std::string_view briefing)
{
    setText(ChangeKind::Briefing, document_.state_.briefing, briefing, data::Mission::kMaxBriefing);
}

ItemId Command::insert(size_t index, int16_t type, std::vector<uint8_t> body)
{
    if (document_.readOnly_)
    {
        return 0;
    }

    Change change;

    change.kind = ChangeKind::Insert;
    change.index = std::min(index, document_.state_.items.size());
    change.id = document_.nextId_++;
    change.type = type;
    change.after = std::move(body);

    const ItemId id = change.id;

    make(std::move(change));

    return id;
}

void Command::replace(ItemId id, std::vector<uint8_t> body)
{
    const size_t index = document_.indexOf(id);

    if (index == MissionDocument::kNowhere || document_.state_.items[index].body == body)
    {
        return;
    }

    Change change;

    change.kind = ChangeKind::Replace;
    change.index = index;
    change.id = id;
    change.type = document_.state_.items[index].type;
    change.before = document_.state_.items[index].body;
    change.after = std::move(body);
    make(std::move(change));
}

void Command::remove(ItemId id)
{
    const size_t index = document_.indexOf(id);

    if (index == MissionDocument::kNowhere)
    {
        return;
    }

    Change change;

    change.kind = ChangeKind::Remove;
    change.index = index;
    change.id = id;
    change.type = document_.state_.items[index].type;
    change.before = document_.state_.items[index].body;
    make(std::move(change));
}

void Command::select(const Selection& picked)
{
    document_.select(picked);
}

} // namespace reborn::editor
