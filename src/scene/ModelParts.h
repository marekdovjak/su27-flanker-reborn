// A model's part as both renderers read it (.claude/docs/scene.md "The picture's shared data", models.md "The parts"):
// whether its visibility's slot bit hides it, and its commands decoded in order into their operations and values
// (from the argument, a slot, a table or the drawing's random numbers), the colour words moved on by them. Each
// renderer composes the part's pose from them in its own numbers: the classic one in 16 bits as the original, the
// modern one in float. Through core's x86 layer.
#pragma once

#include "data/Model.h"
#include "scene/ModelColours.h"

#include <cstdint>

namespace reborn::scene
{

// A command's operation (its word's low 5 bits): scale the three axes or one, move along an axis by the value at the
// model's shift, turn by the value or a quarter either way about the roll, heading or pitch axis; MirroredOnly drops
// the command's flips unless the drawing is mirrored. Any other operation: the part is not drawn.
enum class PartOperation : uint8_t
{
    None = 0,
    Scale = 5,
    MirroredOnly = 6,
    MoveX = 9,
    Roll = 0xA,
    RollQuarter = 0xB,
    RollQuarterBack = 0xC,
    ScaleX = 0xD,
    MoveY = 0x11,
    Heading = 0x12,
    HeadingQuarter = 0x13,
    HeadingQuarterBack = 0x14,
    ScaleY = 0x15,
    MoveZ = 0x19,
    Pitch = 0x1A,
    PitchQuarter = 0x1B,
    PitchQuarterBack = 0x1C,
    ScaleZ = 0x1D,
};

// A command decoded: its operation, its value (negated when the word says so), the axes flipped after it (the
// original flips axis 2, then 0, then 1, each toggling the mirrored drawing).
struct PartCommand
{
    PartOperation operation = PartOperation::None;
    int32_t value = 0;
    bool flip0 = false;
    bool flip1 = false;
    bool flip2 = false;
};

enum class PartStep : uint8_t
{
    Command,  // a command decoded
    End,      // no more: the part's model is drawn
    NotDrawn, // a table's value outside its points, or an unknown operation: the part is not drawn
    Fault,    // a division fault (a table's): the rest of the model's item is left out
};

// The part hidden by its visibility's slot bit (the slot's word inverted unless 0x80).
bool partHidden(const data::ModelPartRecord& part, const ColourWords& colours, const SceneSlots& slots, uint32_t seed,
                SlotReads& reads);

// A part's commands in order. The seed is the drawing's random generator's, moved on by the random values.
class PartCommands
{
public:
    PartCommands(const data::ModelShape& shape, const data::ModelFace& face, ColourWords colours,
                 const SceneSlots& slots, uint32_t& seed)
        : shape_(shape), face_(face), part_(face.part()), colours_(colours), slots_(slots), seed_(seed)
    {
    }

    PartStep next(PartCommand& command, SlotReads& reads);

    // The colour words as the commands moved them on (the part's model reads them).
    const ColourWords& colours() const
    {
        return colours_;
    }

private:
    int32_t slotValue(uint16_t word, SlotReads& reads) const;

    const data::ModelShape& shape_;
    const data::ModelFace& face_;
    data::ModelPartRecord part_;
    ColourWords colours_;
    const SceneSlots& slots_;
    uint32_t& seed_;
    int32_t at_ = 0;
    int32_t value_ = 0; // the original reads it before it is set when the first command's source is 0x400..0x700
};

} // namespace reborn::scene
