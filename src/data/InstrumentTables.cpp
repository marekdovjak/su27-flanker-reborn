#include "data/InstrumentTables.h"

#include "core/X86.h"
#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
template <typename Record>
Record recordFrom(std::span<const uint8_t> bytes)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[i];
    }

    return std::bit_cast<Record>(plain);
}

template <typename Record>
bool recordAt(const PeImage& image, uint32_t address, Record& out)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, sizeof(Record));

    if (!bytes)
    {
        return false;
    }

    out = recordFrom<Record>(*bytes);

    return true;
}

// The text at the address up to its first 0 byte, which must come within kMaxText bytes.
bool textAt(const PeImage& image, uint32_t address, OverlayText& text)
{
    for (size_t i = 0; i < OverlayText::kMaxText; ++i)
    {
        const std::optional<std::span<const uint8_t>> byte = image.bytesAt(address + static_cast<uint32_t>(i), 1);

        if (!byte)
        {
            return false;
        }

        if ((*byte)[0] == 0)
        {
            text.length = static_cast<uint8_t>(i);
            return true;
        }

        text.bytes[i] = static_cast<char>((*byte)[0]);
    }

    return false;
}

// A shape's points after its head; false when it has fewer than none or more than kMaxPoints.
bool headInto(const HudShapeHead& head, InstrumentShape& shape)
{
    shape = InstrumentShape{};

    if (head.count < 0 || static_cast<size_t>(head.count) > InstrumentShape::kMaxPoints)
    {
        return false;
    }

    shape.count = head.count;
    shape.width = head.width;

    return true;
}

bool shapeAt(const PeImage& image, uint32_t address, InstrumentShape& shape)
{
    HudShapeHead head{};
    bool ok = recordAt(image, address, head) && headInto(head, shape);

    for (int32_t i = 0; ok && i < shape.count; ++i)
    {
        ok = recordAt(image,
                      address + static_cast<uint32_t>(sizeof(HudShapeHead) + static_cast<size_t>(i) * sizeof(HudPlace)),
                      shape.points[static_cast<size_t>(i)]);
    }

    return ok;
}

// The part of the file at an offset of its own (counted from kHsiOffsetBase before it), at least `size` bytes.
std::span<const uint8_t> partOf(std::span<const uint8_t> file, uint16_t offset, size_t size)
{
    if (offset < kHsiOffsetBase || size_t{offset} - kHsiOffsetBase + size > file.size())
    {
        return {};
    }

    return file.subspan(size_t{offset} - kHsiOffsetBase);
}

bool shapeIn(std::span<const uint8_t> file, uint16_t offset, InstrumentShape& shape)
{
    const std::span<const uint8_t> head = partOf(file, offset, sizeof(HudShapeHead));

    if (head.empty() || !headInto(recordFrom<HudShapeHead>(head), shape))
    {
        return false;
    }

    const std::span<const uint8_t> points = head.subspan(sizeof(HudShapeHead));
    const size_t count = static_cast<size_t>(shape.count);

    if (points.size() < count * sizeof(HudPlace))
    {
        return false;
    }

    for (size_t i = 0; i < count; ++i)
    {
        shape.points[i] = recordFrom<HudPlace>(points.subspan(i * sizeof(HudPlace)));
    }

    return true;
}

bool symbolIn(std::span<const uint8_t> file, uint16_t offset)
{
    const std::span<const uint8_t> part = partOf(file, offset, 1);
    Symbol symbol;

    return !part.empty() && symbol.open(part) == SymbolError::None;
}
} // namespace

std::optional<InstrumentTables> readInstrumentTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    InstrumentTables t;
    const bool ok =
        recordAt(*image, kInstrumentColoursAddress, t.colours) &&
        recordAt(*image, kSwitchLampsAddress, t.switchLamps) &&
        recordAt(*image, kRightFlapLampsAddress, t.rightFlapLamps) &&
        recordAt(*image, kWarningLampsAddress, t.warningLamps) &&
        recordAt(*image, kRadarWarningLampsAddress, t.radarWarningLamps) &&
        recordAt(*image, kSelectedStationLampsAddress, t.selectedStationLamps) &&
        recordAt(*image, kReadyStationLampsAddress, t.readyStationLamps) &&
        recordAt(*image, kFlagLampsAddress, t.flagLamps) &&
        recordAt(*image, kGroundRightLampAddress, t.groundRightLamp) && recordAt(*image, kAlphaCurveAddress, t.alpha) &&
        recordAt(*image, kLoadCurveAddress, t.load) && recordAt(*image, kTemperatureCurveAddress, t.temperature) &&
        recordAt(*image, kRpmCurveAddress, t.rpm) && recordAt(*image, kHeightCurveAddress, t.height) &&
        recordAt(*image, kAirspeedCurveAddress, t.airspeed) && recordAt(*image, kClimbCurveAddress, t.climb) &&
        recordAt(*image, kTurnCurveAddress, t.turn) && recordAt(*image, kSlipBallAddress, t.slipBall) &&
        recordAt(*image, kAttitudeSlipBallAddress, t.attitudeSlipBall) &&
        recordAt(*image, kAttitudeScaleAddress, t.attitudeScale) && recordAt(*image, kSlipRowsAddress, t.slipRows) &&
        recordAt(*image, kAttitudeSlipRowsAddress, t.attitudeSlipRows) &&
        recordAt(*image, kBankDirectorPointAddress, t.bankDirector) &&
        recordAt(*image, kAttitudePointsAddress, t.attitudePoints) &&
        recordAt(*image, kAttitudeLinesAddress, t.attitudeLines) &&
        shapeAt(*image, kReadoutsShapeAddress, t.readoutsAircraft) &&
        textAt(*image, kCompassGlyphNameAddress, t.compassGlyphName) &&
        textAt(*image, kAttitudeTapeNameAddress, t.attitudeTapeName) && textAt(*image, kHsiNameAddress, t.hsiName) &&
        textAt(*image, kReadoutsGlyphNameAddress, t.readoutsGlyphName) &&
        textAt(*image, kDecoysFormatAddress, t.decoysFormat) && textAt(*image, kRangeFormatAddress, t.rangeFormat) &&
        textAt(*image, kHsiDistanceFormatAddress, t.hsiDistanceFormat) &&
        textAt(*image, kReadoutPitchFormatAddress, t.readoutPitch) &&
        textAt(*image, kReadoutSpeedFormatAddress, t.readoutSpeed) &&
        textAt(*image, kReadoutHeightFormatAddress, t.readoutHeight) &&
        textAt(*image, kReadoutAltitudeFormatAddress, t.readoutAltitude) &&
        textAt(*image, kReadoutLeftRpmFormatAddress, t.readoutRpm[0]) &&
        textAt(*image, kReadoutRightRpmFormatAddress, t.readoutRpm[1]) &&
        recordAt(*image, kRadarScreenColourAddress, t.radarScreenColour) &&
        recordAt(*image, kRadarRouteColourAddress, t.radarRouteColour) &&
        recordAt(*image, kScopeDistancesAddress, t.scopeDistances) &&
        recordAt(*image, kScopeFrameFlagsAddress, t.scopeFrameFlags) &&
        textAt(*image, kRadarScaleFormatAddress, t.radarScaleFormat) &&
        textAt(*image, kRadarCornerNumberFormatAddress, t.radarCornerNumberFormat) &&
        textAt(*image, kRadarScreenGlyphNameAddress, t.radarScreenGlyphName) &&
        textAt(*image, kRadarOwnSideTextAddress, t.radarOwnSideText) &&
        textAt(*image, kRadarAltitudeFormatAddress, t.radarAltitudeFormat) &&
        textAt(*image, kRadarSpeedFormatAddress, t.radarSpeedFormat) &&
        textAt(*image, kRadarDistanceFormatAddress, t.radarDistanceFormat) &&
        textAt(*image, kRadarClosingSpeedFormatAddress, t.radarClosingSpeedFormat);

    if (!ok)
    {
        return std::nullopt;
    }

    for (const std::array<int16_t, 2>& line : t.attitudeLines)
    {
        for (const int16_t point : line)
        {
            if (point < 0 || static_cast<size_t>(point) >= t.attitudePoints.size())
            {
                return std::nullopt;
            }
        }
    }

    return t;
}

int16_t curveAngle(std::span<const CurvePoint> curve, int16_t value)
{
    using core::x86::add;
    using core::x86::idiv;
    using core::x86::mul;
    using core::x86::sub;

    if (curve.empty())
    {
        return 0;
    }

    if (value <= curve.front().value)
    {
        return curve.front().angle;
    }

    if (value >= curve.back().value)
    {
        return curve.back().angle;
    }

    size_t i = 1;

    while (curve[i].value < value)
    {
        ++i;
    }

    const CurvePoint a = curve[i - 1];
    const CurvePoint b = curve[i];
    const int32_t rise = sub(int32_t{b.angle}, int32_t{a.angle});
    const int32_t along = sub(value, a.value);
    const int32_t run = sub(int32_t{b.value}, int32_t{a.value});

    return static_cast<int16_t>(add(idiv(int64_t{mul(rise, along)}, run).quotient, int32_t{a.angle}));
}

bool HsiLayout::open(std::span<const uint8_t> file)
{
    *this = HsiLayout();

    if (file.size() < sizeof(HsiRecord))
    {
        return false;
    }

    const HsiRecord head = recordFrom<HsiRecord>(file);
    bool ok = !partOf(file, head.localizerLengths, 1).empty() && !partOf(file, head.glidePathLengths, 1).empty() &&
              shapeIn(file, head.wantedCourseShape, wantedCourse_) && shapeIn(file, head.legCourseShape, legCourse_) &&
              shapeIn(file, head.driftShape, drift_);

    for (const uint16_t glyph : head.cardGlyphs)
    {
        ok = ok && symbolIn(file, glyph);
    }

    for (const std::array<uint16_t, 12>& quarter : head.numberGlyphs)
    {
        for (const uint16_t glyph : quarter)
        {
            ok = ok && symbolIn(file, glyph);
        }
    }

    if (!ok)
    {
        *this = HsiLayout();
        return false;
    }

    file_ = file;
    head_ = head;

    return true;
}

uint8_t HsiLayout::length(uint16_t table, int32_t index) const
{
    const size_t at = size_t{table} - kHsiOffsetBase + static_cast<size_t>(index);

    return table >= kHsiOffsetBase && index >= 0 && at < file_.size() ? file_[at] : uint8_t{0};
}

} // namespace reborn::data
