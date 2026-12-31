#include "scene/ModelParts.h"

#include "core/X86.h"

namespace reborn::scene
{

namespace x86 = core::x86;

bool partHidden(const data::ModelPartRecord& part, const ColourWords& colours, const SceneSlots& slots, uint32_t seed,
                SlotReads& reads)
{
    const uint16_t visibility = part.visibility;

    if (visibility == 0)
    {
        return false;
    }

    const int32_t slot = (visibility & 0x70) >> 4;
    int32_t value = readSlot((visibility & 0x8000) != 0, slot, colours, slots, seed, reads);

    if ((visibility & 0x80) == 0)
    {
        value = ~value;
    }

    return (static_cast<uint32_t>(value) & (uint32_t{1} << (((visibility & 0xF) - 1) & 0x1F))) != 0;
}

int32_t PartCommands::slotValue(uint16_t word, SlotReads& reads) const
{
    return readSlot((word & 0x8000) != 0, word & 0x3F, colours_, slots_, seed_, reads);
}

PartStep PartCommands::next(PartCommand& out, SlotReads& reads)
{
    if (at_ >= part_.commandCount)
    {
        return PartStep::End;
    }

    const data::ModelCommandRecord command = face_.command(at_++);
    int32_t& value = value_;

    switch (command.word & data::kModelCommandSource)
    {
    case 0x000:
        value = command.argument;
        break;

    case 0x100:
        value = slotValue(command.argument, reads);
        break;

    case 0x200:
    {
        // A table: one point scales the slot's value (y / x), more are a polyline the value is interpolated on; a
        // value before the first point or past the last: the part is not drawn.
        const data::ModelCommandTable table = shape_.commandTable(command.argument);
        const data::ModelCommandTableHead tableHead = table.head();

        value = slotValue(tableHead.slot, reads);

        if (tableHead.count == 1)
        {
            const data::ModelTablePoint p = table.point(0);
            const auto q = x86::idiv(int64_t{x86::mul(value, int32_t{p.y})}, int32_t{p.x});

            if (q.faulted())
            {
                return PartStep::Fault;
            }

            value = q.quotient;

            break;
        }

        data::ModelTablePoint a = table.point(0);

        if (a.x > value)
        {
            return PartStep::NotDrawn;
        }

        if (a.x == value)
        {
            value = a.y;
            break;
        }

        int32_t n = 1;
        int32_t at = 0;
        data::ModelTablePoint b = table.point(1);

        while (b.x < value)
        {
            ++n;

            if (tableHead.count == n)
            {
                return PartStep::NotDrawn;
            }

            ++at;
            a = b;
            b = table.point(at + 1);
        }

        if (b.x == value)
        {
            value = b.y;
        }
        else
        {
            const auto q =
                x86::idiv(int64_t{x86::mul(x86::sub(value, int32_t{a.x}), int32_t{b.y} - a.y)}, int32_t{b.x} - a.x);

            if (q.faulted())
            {
                return PartStep::Fault;
            }

            value = x86::add(q.quotient, int32_t{a.y});
        }

        break;
    }

    case 0x300:
        value = drawRandom(seed_, int32_t{command.argument});
        break;

    case 0x400:
        colours_.moveOn(command.argument & 0x3F);
        break;

    default:
        break;
    }

    if ((command.word & data::kModelCommandNegate) != 0)
    {
        value = x86::neg(value);
    }

    switch (command.word & data::kModelCommandOperation)
    {
    case 0:
    case 5:
    case 6:
    case 9:
    case 0xA:
    case 0xB:
    case 0xC:
    case 0xD:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x15:
    case 0x19:
    case 0x1A:
    case 0x1B:
    case 0x1C:
    case 0x1D:
        break;
    default:
        return PartStep::NotDrawn;
    }

    out.operation = static_cast<PartOperation>(command.word & data::kModelCommandOperation);
    out.value = value;
    out.flip0 = (command.word & data::kModelCommandFlip0) != 0;
    out.flip1 = (command.word & data::kModelCommandFlip1) != 0;
    out.flip2 = (command.word & data::kModelCommandFlip2) != 0;

    return PartStep::Command;
}

} // namespace reborn::scene
