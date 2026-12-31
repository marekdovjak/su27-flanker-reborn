#include "render/classic/ConvexTiles.h"

namespace reborn::render::classic
{

namespace
{

constexpr double kEpsilon = kCutTolerance;

// The diagonal's classes (the higher the better): from a reflex corner to a convex one that stays reflex on one side
// (1); between two reflex corners that both stay reflex (2); from a reflex corner to a convex one, made convex (3);
// that makes one of its two reflex ends convex (4); both (5), both and the two next to each other among the reflex
// corners (6).
constexpr uint32_t kToConvexOneSide = 1;
constexpr uint32_t kBothStayReflex = 2;
constexpr uint32_t kToConvex = 3;
constexpr uint32_t kOneMadeConvex = 4;
constexpr uint32_t kBothMadeConvex = 5;
constexpr uint32_t kBothMadeConvexNeighbours = 6;

// A polygon of the map with this many corners: the original leaves its corners 101 to 111 out of the cut (the later
// ones moved down) while the pieces take their corners from the whole polygon by the same numbers.
constexpr int32_t kSlipCorners = 202;
constexpr int32_t kSlipFirst = 101;
constexpr int32_t kSlipLeftOut = 11;

constexpr size_t kItemHead = 2 + sizeof(data::TerrainPolygonHead); // the record's length, the polygon's head
constexpr size_t kPointBytes = sizeof(data::MapPointRecord);

void put16(std::span<uint8_t> bytes, size_t at, uint16_t value)
{
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8);
}

// An unsigned number of 128 bits, for the square root below.
struct Wide
{
    uint64_t hi = 0;
    uint64_t lo = 0;
};

bool below(const Wide& a, const Wide& b)
{
    return a.hi < b.hi || (a.hi == b.hi && a.lo < b.lo);
}

Wide plus(const Wide& a, const Wide& b)
{
    const uint64_t lo = a.lo + b.lo;

    return Wide{a.hi + b.hi + (lo < a.lo ? 1u : 0u), lo};
}

Wide minus(const Wide& a, const Wide& b)
{
    return Wide{a.hi - b.hi - (a.lo < b.lo ? 1u : 0u), a.lo - b.lo};
}

Wide shiftedRight(const Wide& a, int32_t n) // 0 < n < 64
{
    return Wide{a.hi >> n, (a.lo >> n) | (a.hi << (64 - n))};
}

Wide shiftedLeft(uint64_t a, int32_t n) // 0 <= n < 128
{
    if (n == 0)
    {
        return Wide{0, a};
    }

    if (n >= 64)
    {
        return Wide{a << (n - 64), 0};
    }

    return Wide{a >> (64 - n), a << n};
}

// The square root of a whole number from 0 to 2^53, rounded to the nearest double as the x87's (at the game's 53 bits)
// and SSE2's are: no <cmath> in the portable code. The cut's squared lengths are whole numbers below 2^34 (its
// corners' coordinates are the map's 16-bit ones).
double squareRoot(double whole)
{
    const uint64_t n = static_cast<uint64_t>(whole);

    if (!(whole > 0.0) || static_cast<double>(n) != whole || n > (uint64_t{1} << 53))
    {
        // Never for the cut's lengths: Newton's steps from a first guess.
        if (!(whole > 0.0))
        {
            return 0.0;
        }

        double r = whole > 1.0 ? whole : 1.0;

        for (int32_t i = 0; i < 200; ++i)
        {
            const double next = 0.5 * (r + whole / r);

            if (next == r)
            {
                break;
            }

            r = next;
        }

        return r;
    }

    // The root times 2^s between 2^53 and 2^54: its 53 bits and one more to round by; the bits left a sticky one.
    int32_t log2 = 63;

    while (((n >> log2) & 1u) == 0)
    {
        --log2;
    }

    const int32_t s = 53 - log2 / 2;
    const Wide value = shiftedLeft(n, 2 * s);
    Wide rest = value;
    Wide root{};
    Wide bit{uint64_t{1} << 62, 0}; // 4^63

    while (below(rest, bit))
    {
        bit = shiftedRight(bit, 2);
    }

    while (bit.hi != 0 || bit.lo != 0)
    {
        const Wide trial = plus(root, bit);

        if (!below(rest, trial))
        {
            rest = minus(rest, trial);
            root = plus(shiftedRight(root, 1), bit);
        }
        else
        {
            root = shiftedRight(root, 1);
        }

        bit = shiftedRight(bit, 2);
    }

    const uint64_t t = root.lo; // below 2^54
    uint64_t mantissa = t >> 1;
    const bool half = (t & 1u) != 0;
    const bool sticky = rest.hi != 0 || rest.lo != 0;

    if (half && (sticky || (mantissa & 1u) != 0))
    {
        ++mantissa;
    }

    double result = static_cast<double>(mantissa);

    for (int32_t k = 1 - s; k < 0; ++k)
    {
        result *= 0.5;
    }

    for (int32_t k = 1 - s; k > 0; --k)
    {
        result *= 2.0;
    }

    return result;
}

} // namespace

int32_t ConvexCut::cut(std::span<const CutPoint> points)
{
    const size_t count = points.size();

    if (count > kMaxCorners || count > kMaxPieceCorners)
    {
        return 0;
    }

    for (size_t i = 0; i < count; ++i)
    {
        points_[i] = points[i];
        corners_[i] = static_cast<uint16_t>(i);
    }

    cornersUsed_ = count;
    pieces_[0] = Piece{0, static_cast<uint32_t>(count)};
    pieceCount_ = 1;

    // The signed area (twice), from the first corner with the last before it: none, nothing to cut; turning the other
    // way, the cut works on the polygon mirrored (z negated).
    double area = 0.0;

    if (count > 0)
    {
        size_t before = count - 1;

        for (size_t i = 0; i < count; ++i)
        {
            area = (points_[i].x * points_[before].z - points_[before].x * points_[i].z) + area;
            before = i;
        }
    }

    if (area <= kEpsilon && -kEpsilon <= area)
    {
        return 0;
    }

    if (area < -kEpsilon)
    {
        for (size_t i = 0; i < count; ++i)
        {
            points_[i].z = -points_[i].z;
        }
    }

    // A piece cut is cut again: the new piece first, then the rest of the old one.
    size_t waiting = 0;

    pending_[waiting++] = 0;

    while (waiting > 0)
    {
        const size_t which = pending_[--waiting];
        const size_t made = pieceCount_;

        if (split(which) && waiting + 2 <= pending_.size())
        {
            pending_[waiting++] = static_cast<uint16_t>(which);
            pending_[waiting++] = static_cast<uint16_t>(made);
        }
    }

    return pieceCount_ > 1 ? static_cast<int32_t>(pieceCount_) : 0;
}

std::span<const uint16_t> ConvexCut::piece(int32_t index) const
{
    const Piece& p = pieces_[static_cast<size_t>(index)];

    return std::span<const uint16_t>(corners_.data() + p.first, p.count);
}

bool ConvexCut::split(size_t which)
{
    const Piece piece = pieces_[which];
    const size_t count = piece.count;

    if (count < 4)
    {
        return false;
    }

    ring_[0] = corners_[piece.first + count - 1];

    for (size_t i = 0; i < count; ++i)
    {
        ring_[i + 1] = corners_[piece.first + i];
    }

    ring_[count + 1] = corners_[piece.first];

    // The reflex corners: the turn from the corner before to the one after below the tolerance. More than count - 3
    // of them: the piece stays (the original's list has no room).
    size_t reflexCount = 0;

    for (size_t place = 1; place <= count; ++place)
    {
        const CutPoint& a = at(place - 1);
        const CutPoint& c = at(place);
        const CutPoint& b = at(place + 1);

        if ((b.z - c.z) * (a.x - c.x) - (a.z - c.z) * (b.x - c.x) < -kEpsilon)
        {
            if (reflexCount >= count - 3)
            {
                return false;
            }

            reflex_[reflexCount++] = static_cast<uint16_t>(place);
        }
    }

    if (reflexCount == 0)
    {
        return false;
    }

    for (size_t i = 0; i < reflexCount; ++i)
    {
        kind_[i] = 0;
        target_[i] = 0;
    }

    uint32_t best = rateBetweenReflex(count, reflexCount);

    if (best < kToConvex)
    {
        best = rateToConvex(count, reflexCount, best);
    }

    if (best == 0)
    {
        return false;
    }

    // The best class's shortest diagonal, the first of equal length.
    bool any = false;
    size_t from = 0;
    size_t to = 0;
    double shortest = 0.0;

    for (size_t i = 0; i < reflexCount; ++i)
    {
        if (kind_[i] != best || (any && shortest <= length_[i]))
        {
            continue;
        }

        any = true;
        from = reflex_[i];
        to = target_[i];
        shortest = length_[i];
    }

    const size_t low = from < to ? from : to;
    const size_t high = from < to ? to : from;
    const size_t span = high - low;

    // A diagonal along a side would give the same piece again (the original would cut it for ever): never seen.
    if (span < 2 || span > count - 2 || cornersUsed_ + span + 1 > corners_.size() || pieceCount_ >= pieces_.size())
    {
        return false;
    }

    // The new piece: the ring from the low end to the high one; the old one keeps its corners up to the low end and
    // from the high end on.
    Piece made{static_cast<uint32_t>(cornersUsed_), static_cast<uint32_t>(span + 1)};

    for (size_t place = low; place <= high; ++place)
    {
        corners_[cornersUsed_++] = ring_[place];
    }

    pieces_[pieceCount_++] = made;

    size_t out = piece.first + low;

    for (size_t place = high; place <= count; ++place)
    {
        corners_[out++] = ring_[place];
    }

    pieces_[which].count = static_cast<uint32_t>(count + 1 - span);

    return true;
}

uint32_t ConvexCut::rateBetweenReflex(size_t count, size_t reflexCount)
{
    uint32_t best = 0;

    for (size_t ia = 0; ia + 1 < reflexCount; ++ia)
    {
        const size_t a = reflex_[ia];
        const CutPoint& pa = at(a);
        uint32_t ended = 0; // a crossing side, or a diagonal of class 5 or 6, ends the search from a

        for (size_t ib = ia + 1; ib < reflexCount && ended == 0; ++ib)
        {
            const size_t b = reflex_[ib];

            if (b == a + 1)
            {
                continue;
            }

            const CutPoint& pb = at(b);
            double nx = pb.x - pa.x;
            double ny = pa.z - pb.z;
            const double length = nx * nx + ny * ny;
            const double inverse = 1.0 / squareRoot(length);

            nx = inverse * nx;
            ny = inverse * ny;

            const double offset = inverse * (pa.x * pb.z - pb.x * pa.z);

            // A side of the ring that meets the diagonal (not the ones at its ends; the closing side from the last
            // corner to the first is not looked at).
            for (size_t side = 1; side < count; ++side)
            {
                if (side + 1 == a || side == a || side + 1 == b || side == b)
                {
                    continue;
                }

                const CutPoint& e0 = at(side);
                const CutPoint& e1 = at(side + 1);
                const double s0 = e0.z * nx + e0.x * ny + offset;
                const double s1 = e1.z * nx + e1.x * ny + offset;

                if ((-kEpsilon <= s0 || -kEpsilon <= s1) && (s0 <= kEpsilon || s1 <= kEpsilon))
                {
                    const double t0 = (pa.x - e0.x) * (e1.z - e0.z) - (pa.z - e0.z) * (e1.x - e0.x);
                    const double t1 = (pb.x - e0.x) * (e1.z - e0.z) - (pb.z - e0.z) * (e1.x - e0.x);

                    if ((t0 <= kEpsilon || t1 <= kEpsilon) && (-kEpsilon <= t0 || -kEpsilon <= t1))
                    {
                        ended = 1;
                        break;
                    }
                }
            }

            // The corners next to each end against the diagonal: rated even when a side meets it.
            const CutPoint& aNextPoint = at(a + 1);
            const CutPoint& aPrevPoint = at(a - 1);
            const CutPoint& bNextPoint = at(b + 1);
            const CutPoint& bPrevPoint = at(b - 1);
            const double aNext = (aNextPoint.z - pa.z) * nx + (aNextPoint.x - pa.x) * ny;
            const double aPrev = (pa.z - aPrevPoint.z) * nx + (pa.x - aPrevPoint.x) * ny;
            const double bNext = (pb.z - bNextPoint.z) * nx + (pb.x - bNextPoint.x) * ny;
            const double bPrev = (bPrevPoint.z - pb.z) * nx + (bPrevPoint.x - pb.x) * ny;

            if (!((kEpsilon < aNext || kEpsilon < aPrev) && (kEpsilon < bNext || kEpsilon < bPrev)))
            {
                continue;
            }

            const bool aStays = aNext <= -kEpsilon || aPrev <= -kEpsilon;
            const bool bStays = bNext <= -kEpsilon || bPrev <= -kEpsilon;

            if (aStays)
            {
                if (kind_[ia] == 0)
                {
                    kind_[ia] = kBothStayReflex;
                    target_[ia] = static_cast<uint16_t>(b);
                    length_[ia] = length;
                }
                else if (kind_[ia] == kBothStayReflex && length < length_[ia])
                {
                    target_[ia] = static_cast<uint16_t>(b);
                    length_[ia] = length;
                }

                if (bStays)
                {
                    if (kind_[ib] == 0)
                    {
                        kind_[ib] = kBothStayReflex;
                        target_[ib] = static_cast<uint16_t>(a);
                        length_[ib] = length;
                    }

                    best = best < kBothStayReflex ? kBothStayReflex : best;
                }
                else
                {
                    if (kind_[ib] == 0 || kind_[ib] == kBothStayReflex)
                    {
                        kind_[ib] = kOneMadeConvex;
                        target_[ib] = static_cast<uint16_t>(a);
                        length_[ib] = length;
                    }
                    else if (kind_[ib] == kOneMadeConvex && length < length_[ib])
                    {
                        target_[ib] = static_cast<uint16_t>(a);
                        length_[ib] = length;
                    }

                    best = best < kOneMadeConvex ? kOneMadeConvex : best;
                }
            }
            else if (bStays)
            {
                if (kind_[ia] == 0 || kind_[ia] == kBothStayReflex)
                {
                    kind_[ia] = kOneMadeConvex;
                    target_[ia] = static_cast<uint16_t>(b);
                    length_[ia] = length;
                }
                else if (kind_[ia] == kOneMadeConvex && length < length_[ia])
                {
                    target_[ia] = static_cast<uint16_t>(b);
                    length_[ia] = length;
                }

                best = best < kOneMadeConvex ? kOneMadeConvex : best;
            }
            else
            {
                const bool neighbours = ib == ia + 1 || (ia == 0 && ib == reflexCount - 1);
                const uint32_t kind = neighbours ? kBothMadeConvexNeighbours : kBothMadeConvex;

                ended = kind;
                best = best < kind ? kind : best;

                if (kind_[ia] < kind)
                {
                    kind_[ia] = kind;
                    target_[ia] = static_cast<uint16_t>(b);
                    length_[ia] = length;
                }
                else if (kind_[ia] == kind && length < length_[ia])
                {
                    target_[ia] = static_cast<uint16_t>(b);
                    length_[ia] = length;
                }

                if (kind_[ib] < kind)
                {
                    kind_[ib] = kind;
                    target_[ib] = static_cast<uint16_t>(a);
                    length_[ib] = length;
                }
            }
        }
    }

    return best;
}

uint32_t ConvexCut::rateToConvex(size_t count, size_t reflexCount, uint32_t best)
{
    for (size_t ia = 0; ia < reflexCount; ++ia)
    {
        const size_t a = reflex_[ia];
        const CutPoint& pa = at(a);
        const CutPoint& next = at(a + 1);
        const CutPoint& previous = at(a - 1);
        size_t skip = 0; // the reflex corners passed over in the ring

        for (size_t other = 1; other <= count; ++other)
        {
            if (skip < reflexCount && reflex_[skip] == other)
            {
                ++skip;
                continue;
            }

            const CutPoint& po = at(other);
            const double dx = po.x - pa.x;
            const double dz = po.z - pa.z;
            const double sNext = (next.z - pa.z) * dx - (next.x - pa.x) * dz;
            const double sPrev = (pa.z - previous.z) * dx - (pa.x - previous.x) * dz;

            if (!(kEpsilon < sNext || kEpsilon < sPrev))
            {
                continue;
            }

            if (sNext <= -kEpsilon || sPrev <= -kEpsilon)
            {
                best = best == 0 ? kToConvexOneSide : best;

                if (kind_[ia] == 0)
                {
                    kind_[ia] = kToConvexOneSide;
                    target_[ia] = static_cast<uint16_t>(other);
                    length_[ia] = dx * dx + dz * dz;
                }
                else if (kind_[ia] == kToConvexOneSide)
                {
                    const double length = dx * dx + dz * dz;

                    if (length < length_[ia])
                    {
                        target_[ia] = static_cast<uint16_t>(other);
                        length_[ia] = length;
                    }
                }

                continue;
            }

            if (kind_[ia] < kToConvex)
            {
                kind_[ia] = kToConvex;
                target_[ia] = static_cast<uint16_t>(other);
                length_[ia] = dx * dx + dz * dz;
                best = best < kToConvex ? kToConvex : best;
            }
            else
            {
                const double length = dx * dx + dz * dz;

                if (length < length_[ia])
                {
                    target_[ia] = static_cast<uint16_t>(other);
                    length_[ia] = length;
                }
            }

            // Two reflex corners: a corner the second one's angle sees too takes the first's diagonal at once, and
            // the second is not looked at.
            if (reflexCount == 2 && ia == 0)
            {
                const size_t second = reflex_[1];
                const CutPoint& p2 = at(second);
                const CutPoint& p2Prev = at(second - 1);
                const CutPoint& p2Next = at(second + 1);

                if (kEpsilon < (p2.z - p2Prev.z) * (po.x - p2.x) - (p2.x - p2Prev.x) * (po.z - p2.z) &&
                    kEpsilon < (p2Next.z - p2.z) * (po.x - p2.x) - (p2Next.x - p2.x) * (po.z - p2.z))
                {
                    best = kOneMadeConvex;
                    kind_[ia] = kOneMadeConvex;
                    target_[ia] = static_cast<uint16_t>(other);

                    return best;
                }
            }
        }
    }

    return best;
}

void ConvexTiles::setStorage(std::span<uint8_t> bytes, std::span<Entry> table)
{
    bytes_ = bytes;
    table_ = table;
    reset();
}

void ConvexTiles::reset()
{
    used_ = 0;
    entries_ = 0;

    for (Entry& entry : table_)
    {
        entry = Entry{};
    }
}

ConvexTiles::Entry* ConvexTiles::find(const uint8_t* key)
{
    const size_t mask = table_.size() - 1;
    size_t at = static_cast<size_t>((reinterpret_cast<uintptr_t>(key) >> 1) * 0x9E3779B1u) & mask;

    while (table_[at].key != nullptr && table_[at].key != key)
    {
        at = (at + 1) & mask;
    }

    return &table_[at];
}

data::TerrainTile ConvexTiles::tile(const data::TerrainTile& tile)
{
    const std::span<const uint8_t> items = tile.itemBytes();

    if (table_.empty() || !tile.present() || tile.count() <= 0 || items.empty())
    {
        return tile;
    }

    Entry* entry = find(items.data());

    if (entry->key == nullptr)
    {
        if ((entries_ + 1) * 4 > table_.size() * 3)
        {
            reset();
            entry = find(items.data());
        }

        Entry made;

        made.key = items.data();

        if (!make(tile, made))
        {
            reset();
            entry = find(items.data());

            if (!make(tile, made))
            {
                return tile;
            }
        }

        *entry = made;
        ++entries_;
    }

    if (!entry->cut)
    {
        return tile;
    }

    return data::TerrainTile::ofItems(entry->count, bytes_.subspan(entry->offset, entry->size));
}

bool ConvexTiles::make(const data::TerrainTile& tile, Entry& entry)
{
    size_t out = used_;
    int32_t made = 0;
    bool changed = false;
    data::TerrainItemCursor cursor = tile.items();
    data::TerrainItem item;

    const auto copy = [&](std::span<const uint8_t> record)
    {
        if (bytes_.size() - out < record.size())
        {
            return false;
        }

        for (size_t i = 0; i < record.size(); ++i)
        {
            bytes_[out + i] = record[i];
        }

        out += record.size();
        ++made;

        return true;
    };

    while (cursor.next(item))
    {
        // The record: its length before the item's bytes.
        const std::span<const uint8_t> record(item.bytes.data() - 2, item.bytes.size() + 2);

        if (item.classId != data::MapClass::Polygon)
        {
            if (!copy(record))
            {
                return false;
            }

            continue;
        }

        const data::TerrainPolygon polygon = item.polygon();
        const int32_t corners = polygon.head().count;
        int32_t cut = 0;

        if (corners > 0 && corners <= static_cast<int32_t>(ConvexCut::kMaxCorners))
        {
            int32_t n = 0;

            for (int32_t i = 0; i < corners; ++i)
            {
                if (corners == kSlipCorners && i >= kSlipFirst && i < kSlipFirst + kSlipLeftOut)
                {
                    continue;
                }

                const data::MapPointRecord point = polygon.point(i);

                points_[static_cast<size_t>(n++)] =
                    CutPoint{static_cast<double>(point.z), static_cast<double>(point.x)};
            }

            cut = cut_.cut(std::span<const CutPoint>(points_.data(), static_cast<size_t>(n)));
        }

        if (cut <= 0)
        {
            if (!copy(record))
            {
                return false;
            }

            continue;
        }

        changed = true;
        ++polygonsCut_;

        const std::span<const uint8_t> head = item.bytes.first(sizeof(data::TerrainPolygonHead));

        for (int32_t p = 0; p < cut; ++p)
        {
            const std::span<const uint16_t> piece = cut_.piece(p);
            const size_t size = kItemHead + kPointBytes * piece.size();

            if (bytes_.size() - out < size)
            {
                return false;
            }

            const std::span<uint8_t> to = bytes_.subspan(out, size);

            put16(to, 0, static_cast<uint16_t>(size - 2));

            for (size_t i = 0; i < head.size(); ++i)
            {
                to[2 + i] = head[i];
            }

            put16(to, 2 + offsetof(data::TerrainPolygonHead, count), static_cast<uint16_t>(piece.size()));

            for (size_t j = 0; j < piece.size(); ++j)
            {
                // The polygon's own corner of that number (for the polygon of the slip, not the corner cut).
                const size_t from = sizeof(data::TerrainPolygonHead) + kPointBytes * piece[j];

                for (size_t k = 0; k < kPointBytes; ++k)
                {
                    to[kItemHead + kPointBytes * j + k] = item.bytes[from + k];
                }
            }

            out += size;
            ++made;
        }
    }

    if (!changed)
    {
        entry.cut = false;
        return true;
    }

    if (made > 0x7FFF)
    {
        entry.cut = false;
        return true;
    }

    entry.cut = true;
    entry.offset = static_cast<uint32_t>(used_);
    entry.size = static_cast<uint32_t>(out - used_);
    entry.count = static_cast<int16_t>(made);
    used_ = out;

    return true;
}

} // namespace reborn::render::classic
