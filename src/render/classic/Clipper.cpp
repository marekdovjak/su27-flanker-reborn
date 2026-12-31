#include "render/classic/Clipper.h"

#include <array>
#include <utility>

namespace reborn::render::classic
{

namespace
{

namespace x86 = core::x86;

// The original's working memory that this clipper keeps byte for byte, because the side codes can run on into it:
// the side codes of the corners emitted on a side of the screen from the start, then the three corners the clipper
// makes (C, B, A, 8 bytes each), then two bytes nothing uses. Past them lie the original's step routines.
constexpr int32_t kFrameBytes = 102;
constexpr int32_t kCornerC = 76;
constexpr int32_t kCornerB = 84;
constexpr int32_t kCornerA = 92;

// A corner the clipper's registers point at: an input corner (its index), one of its own three, or none.
constexpr int32_t kRefA = -1;
constexpr int32_t kRefB = -2;
constexpr int32_t kRefC = -3;
constexpr int32_t kRefNone = -4;

// The 16-bit quotient of a 32-bit dividend (idiv r/m16).
struct Short
{
    int16_t value;
    x86::DivisionFault fault;
};

Short idiv16(int32_t dividend, int16_t divisor)
{
    const x86::Division<int16_t> q = x86::idiv(dividend, divisor);

    return {q.quotient, q.fault};
}

// Ends the walk: the reason travels up as the status (no exceptions in the portable code).
struct Stop
{
    ClipStatus status = ClipStatus::Done;
    x86::DivisionFault fault = x86::DivisionFault::None;
};

class Clipper
{
public:
    Clipper(int16_t halfWidth, int16_t halfHeight, std::span<ScreenPoint> out, std::span<const ClipCorner> corners,
            std::span<const uint16_t> indices, bool closed)
        : halfWidth_(halfWidth), halfHeight_(halfHeight), out_(out), corners_(corners), indices_(indices),
          indexed_(!indices.empty()), closed_(closed)
    {
    }

    ClipResult run(int32_t count);

private:
    // ---- the corners ----

    // The corner a register points at, read (an input corner, or the clipper's own from its working memory).
    bool read(int32_t ref, ClipCorner& corner)
    {
        if (ref >= 0)
        {
            if (static_cast<size_t>(ref) >= corners_.size())
            {
                return stop(ClipStatus::ReadPastEnd);
            }

            corner = corners_[static_cast<size_t>(ref)];

            return true;
        }

        if (ref == kRefNone)
        {
            return stop(ClipStatus::ReadPastEnd);
        }

        if (ref == kRefA && !cornerAWritten_)
        {
            return stop(ClipStatus::Uninitialised);
        }

        const int32_t at = place(ref);

        corner = {word(at), word(at + 2), word(at + 4), static_cast<uint16_t>(word(at + 6))};

        return true;
    }

    static int32_t place(int32_t ref)
    {
        return ref == kRefA ? kCornerA : ref == kRefB ? kCornerB : kCornerC;
    }

    int16_t word(int32_t at) const
    {
        return static_cast<int16_t>(frame_[static_cast<size_t>(at)] | (frame_[static_cast<size_t>(at) + 1] << 8));
    }

    void setWord(int32_t at, int16_t value)
    {
        frame_[static_cast<size_t>(at)] = static_cast<uint8_t>(value);
        frame_[static_cast<size_t>(at) + 1] = static_cast<uint8_t>(static_cast<uint16_t>(value) >> 8);
    }

    bool code(int32_t ref, uint16_t& value)
    {
        ClipCorner corner{};

        if (!read(ref, corner))
        {
            return false;
        }

        value = corner.code;

        return true;
    }

    bool stop(ClipStatus status, x86::DivisionFault fault = x86::DivisionFault::None)
    {
        if (stop_.status == ClipStatus::Done)
        {
            stop_ = {status, fault};
        }

        return false;
    }

    // ---- the steps: the next corner (the edge esi -> edi moves on by one), one back ----

    // The input corner at a place of the walk: the index's corner, or the place itself.
    int32_t cornerAt(int32_t place) const
    {
        if (!indexed_)
        {
            return place >= 0 ? place : kRefNone;
        }

        if (place < 0 || static_cast<size_t>(place) >= indices_.size())
        {
            return kRefNone; // the original reads the word past the indices; used only if the walk goes on
        }

        return indices_[static_cast<size_t>(place)];
    }

    // esi = edi, edi = the next corner, one fewer left; true while some are left (the original's JG).
    bool next()
    {
        esi_ = edi_;
        ++place_;
        edi_ = cornerAt(place_);
        remaining_ = x86::sub(remaining_, int16_t{1});

        return remaining_ > 0;
    }

    void previous()
    {
        --place_;
        remaining_ = x86::add(remaining_, int16_t{1});
    }

    // ---- the pieces ----

    bool intersectEdge(uint8_t mask, int32_t target, uint16_t& result);
    bool emitVertex();
    bool clipPolygon();

    int16_t halfWidth_;
    int16_t halfHeight_;
    std::span<ScreenPoint> out_;
    std::span<const ClipCorner> corners_;
    std::span<const uint16_t> indices_;
    bool indexed_;
    bool closed_;

    std::array<uint8_t, kFrameBytes> frame_{};
    bool cornerAWritten_ = false;
    int16_t numerator_ = 0; // the chosen plane's distances, kept from one edge to the next as the original keeps them
    int16_t denominator_ = 0;
    bool fractionWritten_ = false;
    int16_t inside_ = 0;    // the corners met inside the view
    int16_t sideRun_ = 0;   // the side codes kept
    int16_t remaining_ = 0; // the corners left
    int32_t place_ = 0;     // the walk's place in the corners or the indices
    int32_t written_ = 0;   // the points emitted
    int32_t esi_ = kRefNone;
    int32_t edi_ = kRefNone;
    int32_t ebx_ = kRefNone;
    int32_t rounds_ = 0;
    int32_t roundLimit_ = 0;
    Stop stop_;
};

// The edge esi -> edi against the nearest of the planes in the mask: the corner written into the target, its outcode
// the one of its coordinates (z <= 0 near) within the two ends' codes; the result the mask's planes still to cut (the
// mask AND the new code with the plane cut).
bool Clipper::intersectEdge(uint8_t mask, int32_t target, uint16_t& result)
{
    ClipCorner a{};
    ClipCorner b{};

    if (!read(esi_, a) || !read(edi_, b))
    {
        return false;
    }

    uint8_t plane = 0;
    int16_t best = 0x7FFF;

    const auto tryPlane = [&](uint8_t bit, int16_t numerator, int16_t denominator)
    {
        const Short t = idiv16(x86::mul(int32_t{numerator}, int32_t{0x4000}), denominator);

        if (t.fault != x86::DivisionFault::None)
        {
            return stop(ClipStatus::DivisionFault, t.fault);
        }

        if (t.value < best)
        {
            best = t.value;
            numerator_ = numerator;
            denominator_ = denominator;
            fractionWritten_ = true;
            plane = bit;
        }

        return true;
    };

    if ((mask & kOutNear) != 0)
    {
        const int16_t n = x86::sub(a.z, int16_t{1});

        if (!tryPlane(kOutNear, n, x86::sub(a.z, b.z)))
        {
            return false;
        }
    }

    if ((mask & kOutXPlus) != 0)
    {
        const int16_t n = x86::sub(a.z, a.x);

        if (!tryPlane(kOutXPlus, n, x86::add(x86::sub(n, b.z), b.x)))
        {
            return false;
        }
    }

    if ((mask & kOutXMinus) != 0)
    {
        const int16_t n = x86::add(a.z, a.x);

        if (!tryPlane(kOutXMinus, n, x86::sub(x86::sub(n, b.z), b.x)))
        {
            return false;
        }
    }

    if ((mask & kOutYPlus) != 0)
    {
        const int16_t n = x86::sub(a.z, a.y);

        if (!tryPlane(kOutYPlus, n, x86::add(x86::sub(n, b.z), b.y)))
        {
            return false;
        }
    }

    if ((mask & kOutYMinus) != 0)
    {
        const int16_t n = x86::add(a.z, a.y);

        if (!tryPlane(kOutYMinus, n, x86::sub(x86::sub(n, b.z), b.y)))
        {
            return false;
        }
    }

    if (!fractionWritten_)
    {
        return stop(ClipStatus::Uninitialised);
    }

    // From the end the fraction counts from: a negative distance measures from the other end.
    int16_t fraction = numerator_;
    ClipCorner from = a;
    ClipCorner to = b;

    if (numerator_ < 0)
    {
        fraction = x86::neg(x86::sub(numerator_, denominator_));
        from = b;
        to = a;
    }

    const int32_t at = place(target);
    const Short x = idiv16(x86::mul(int32_t{x86::sub(to.x, from.x)}, int32_t{fraction}), denominator_);

    if (x.fault != x86::DivisionFault::None)
    {
        return stop(ClipStatus::DivisionFault, x.fault);
    }

    setWord(at, x86::add(x.value, from.x));

    const Short y = idiv16(x86::mul(int32_t{x86::sub(to.y, from.y)}, int32_t{fraction}), denominator_);

    if (y.fault != x86::DivisionFault::None)
    {
        return stop(ClipStatus::DivisionFault, y.fault);
    }

    setWord(at + 2, x86::add(y.value, from.y));

    const int16_t cx = word(at);
    const int16_t cy = word(at + 2);
    int16_t z = 0;

    if ((plane & kOutNear) != 0)
    {
        z = 1;
    }
    else if ((plane & (kOutXMinus | kOutXPlus)) != 0)
    {
        z = (plane & kOutXMinus) != 0 ? x86::neg(cx) : cx;
    }
    else
    {
        z = (plane & kOutYMinus) != 0 ? x86::neg(cy) : cy;
    }

    setWord(at + 4, z);

    uint16_t made = 0;

    if (!(z > 0))
    {
        made |= kOutNear;
    }

    if (!(z > cx))
    {
        made |= kOutXPlus;
    }

    if (!(z > cy))
    {
        made |= kOutYPlus;
    }

    const int16_t minusZ = x86::neg(z);

    if (!(minusZ < cx))
    {
        made |= kOutXMinus;
    }

    if (!(minusZ < cy))
    {
        made |= kOutYMinus;
    }

    made &= static_cast<uint16_t>(a.code | b.code);
    setWord(at + 6, static_cast<int16_t>(made));

    if (target == kRefA)
    {
        cornerAWritten_ = true;
    }

    result = static_cast<uint16_t>(mask & static_cast<uint8_t>(made | plane));

    return true;
}

// The corner ebx projected into the output: its side codes kept (a corner on a side already held twice running
// replaces the last one; one on the screen's corner where the one before last was is left out), each coordinate on a
// side the half size, else the coordinate times the half size over z.
bool Clipper::emitVertex()
{
    ClipCorner corner{};

    if (!read(ebx_, corner))
    {
        return false;
    }

    const uint8_t sides = static_cast<uint8_t>(corner.code & 0x0F);

    if (sides == 0)
    {
        sideRun_ = 0;
    }
    else
    {
        int32_t at = sideRun_;
        bool keep = true;

        if (sideRun_ >= 2)
        {
            if ((frame_[static_cast<size_t>(at - 1)] & frame_[static_cast<size_t>(at - 2)] & sides) != 0)
            {
                sideRun_ = x86::sub(sideRun_, int16_t{1});
                --written_;
                --at;

                if ((sides & 0x03) != 0 && (sides & 0x0C) != 0 && sides == frame_[static_cast<size_t>(at - 1)])
                {
                    keep = false;
                }
            }
        }

        if (!keep)
        {
            return true;
        }

        if (at < 0 || at >= kFrameBytes)
        {
            return stop(ClipStatus::SideCodesOverrun);
        }

        frame_[static_cast<size_t>(at)] = sides;
        sideRun_ = x86::add(sideRun_, int16_t{1});
    }

    if (written_ < 0 || static_cast<size_t>(written_) >= out_.size())
    {
        return stop(ClipStatus::OutputFull);
    }

    ScreenPoint& point = out_[static_cast<size_t>(written_)];

    if ((sides & (kOutXMinus | kOutXPlus)) != 0)
    {
        point.x = (sides & kOutXMinus) != 0 ? x86::neg(halfWidth_) : halfWidth_;
    }
    else
    {
        const Short x = idiv16(x86::mul(int32_t{corner.x}, int32_t{halfWidth_}), corner.z);

        if (x.fault != x86::DivisionFault::None)
        {
            return stop(ClipStatus::DivisionFault, x.fault);
        }

        point.x = x.value;
    }

    if ((sides & (kOutYMinus | kOutYPlus)) != 0)
    {
        point.y = (sides & kOutYPlus) != 0 ? halfHeight_ : x86::neg(halfHeight_);
    }
    else
    {
        const Short y = idiv16(x86::mul(int32_t{corner.y}, int32_t{halfHeight_}), corner.z);

        if (y.fault != x86::DivisionFault::None)
        {
            return stop(ClipStatus::DivisionFault, y.fault);
        }

        point.y = y.value;
    }

    ++written_;

    return true;
}

// The walk over the edges esi -> edi, the original's flow step for step (its labels in the comments): returns false
// when it stopped early (stop_ says why), true at its end.
bool Clipper::clipPolygon()
{
    uint16_t cx = 0;
    uint16_t value = 0;
    uint16_t ax = 0;
    int32_t pushed = kRefNone;

    ebx_ = esi_;

    if (!code(esi_, value))
    {
        return false;
    }

    if ((value & kOutNear) != 0)
    {
        // The first corner behind the near plane: on to the first one in front, and the edge cut there.
        for (;;)
        {
            if (!code(edi_, value))
            {
                return false;
            }

            if ((value & kOutNear) == 0)
            {
                break;
            }

            if (!next())
            {
                return true;
            }
        }

        std::swap(esi_, edi_);
        ebx_ = kRefA;

        if (!intersectEdge(kOutNear, ebx_, ax))
        {
            return false;
        }

        std::swap(esi_, edi_);
    }

    if (!code(ebx_, cx))
    {
        return false;
    }

inside_or_out: // 0x410ED4: the edge's start code in cx
    if (++rounds_ > roundLimit_)
    {
        return stop(ClipStatus::LoopsForEver);
    }

    if (cx == 0)
    {
        inside_ = x86::add(inside_, int16_t{1});

        if (!code(edi_, value))
        {
            return false;
        }

        if (value == 0)
        {
            ebx_ = edi_;

            if (!emitVertex())
            {
                return false;
            }

            const bool more = next();

            if (!code(esi_, cx))
            {
                return false;
            }

            if (more)
            {
                goto inside_or_out;
            }

            return true;
        }

        // 0x410EFE: the edge leaves the view.
        ebx_ = kRefB;

        if (!intersectEdge(static_cast<uint8_t>(value), ebx_, ax))
        {
            return false;
        }

        if ((ax & kOutNear) != 0)
        {
            goto behind;
        }

        if (!emitVertex() || !code(ebx_, cx))
        {
            return false;
        }

        goto inside_or_out;
    }

    // 0x410F21: the start outside.
    if (!code(edi_, value))
    {
        return false;
    }

    if ((value & cx) == 0)
    {
        std::swap(esi_, edi_);
        ebx_ = kRefB;

        if (!intersectEdge(static_cast<uint8_t>(cx), ebx_, ax))
        {
            return false;
        }

        std::swap(esi_, edi_);

        if (!code(ebx_, value))
        {
            return false;
        }

        if ((value & kOutNear) == 0)
        {
            const uint16_t saved = ax;

            if (!emitVertex() || !code(ebx_, value))
            {
                return false;
            }

            cx = static_cast<uint16_t>(saved ^ value);

            goto inside_or_out;
        }
    }

    // 0x410F58
    if (!code(edi_, value))
    {
        return false;
    }

    if ((value & kOutNear) != 0)
    {
        ebx_ = kRefB;

        if (!intersectEdge(kOutNear, ebx_, ax))
        {
            return false;
        }

    behind: // 0x410F72: the corner on the near plane emitted, the corners behind it passed over.
        if (!emitVertex())
        {
            return false;
        }

        pushed = ebx_;

        for (;;)
        {
            if (!next())
            {
                // 0x410FA8: the end came behind the near plane; closed, the edge back to the first cut.
                esi_ = pushed;

                if (!closed_)
                {
                    return true;
                }

                edi_ = kRefA;

                if (!code(esi_, cx))
                {
                    return false;
                }

                goto inside_or_out;
            }

            if (!code(edi_, value))
            {
                return false;
            }

            if ((value & kOutNear) == 0)
            {
                break;
            }
        }

        ebx_ = kRefC;
        std::swap(esi_, edi_);

        if (!intersectEdge(kOutNear, ebx_, ax))
        {
            return false;
        }

        esi_ = pushed;
        edi_ = ebx_;
        previous();

        if (!code(esi_, cx))
        {
            return false;
        }

        goto inside_or_out;
    }

    // 0x410FC2: the end outside too; a corner of the screen it reaches is emitted.
    if (cx != value && (value & 0x03) != 0 && (value & 0x0C) != 0)
    {
        ebx_ = edi_;

        if (!emitVertex())
        {
            return false;
        }
    }

    {
        const bool more = next();

        if (!code(esi_, cx))
        {
            return false;
        }

        if (more)
        {
            goto inside_or_out;
        }
    }

    return true;
}

ClipResult Clipper::run(int32_t count)
{
    remaining_ = static_cast<int16_t>(count);

    // Each round of the walk passes an edge or cuts one at a plane: a run that ends needs a few per corner.
    roundLimit_ = 32 * (static_cast<int32_t>(static_cast<uint16_t>(count)) + 2);
    place_ = 0;
    edi_ = cornerAt(0);
    esi_ = edi_;

    if (closed_)
    {
        esi_ = cornerAt(static_cast<int32_t>(static_cast<uint16_t>(count)) - 1);
    }

    if (!clipPolygon())
    {
        return {0, stop_.status, stop_.fault};
    }

    int16_t points = static_cast<int16_t>(written_);

    if (inside_ == 0 && written_ <= 2)
    {
        points = 0;
    }

    return {points, ClipStatus::Done, x86::DivisionFault::None};
}

} // namespace

ClipResult clipAndProject(int16_t halfWidth, int16_t halfHeight, std::span<ScreenPoint> out,
                          std::span<const ClipCorner> corners, bool closed)
{
    Clipper clipper(halfWidth, halfHeight, out, corners, {}, closed);

    return clipper.run(static_cast<int32_t>(corners.size()));
}

ClipResult clipIndexed(int16_t halfWidth, int16_t halfHeight, std::span<ScreenPoint> out,
                       std::span<const ClipCorner> corners, std::span<const uint16_t> indices, bool closed)
{
    if (indices.size() <= 1)
    {
        return {0, ClipStatus::Done, core::x86::DivisionFault::None};
    }

    Clipper clipper(halfWidth, halfHeight, out, corners, indices, closed);

    return clipper.run(static_cast<int32_t>(indices.size()));
}

} // namespace reborn::render::classic
