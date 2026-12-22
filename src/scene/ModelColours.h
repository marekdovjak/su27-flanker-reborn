// What a model's colours are drawn from, for both renderers (.claude/docs/scene.md "The picture's shared data"): the
// scene's slots of a picture (.claude/docs/models.md "The scene's slots"), a model's colour words (its own table, the
// defaults or an object's state words), a colour word resolved through them, and a resolved word's ramp, brightness
// and lighting as the original's shading reads them; and the drawing's random numbers. The shade's frame index is the
// renderer's (render/classic's Shading.h). Through core's x86 layer.
#pragma once

#include "data/Model.h"
#include "data/PictureTables.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace reborn::scene
{

// The scene's slots of one picture: FSIM.LBB's, then those the picture writes from the camera's flags and the
// simulation's steps (slot 0 the night's light points, 1..4 and 7 the steps' clocks, 5 and 6 the dusk's and the
// twilight's); slots 62 and 63 read the drawing's seed as it stands.
class SceneSlots
{
public:
    // `fraction` (1/65536 of a step) puts the picture's moment between the steps (the smooth motion's, render-modern.md
    // "Smooth motion"): the turning slots (1, 2) and the swinging ones (3, 4) at the moment, the blinking one (7) by
    // its whole step; 0 gives the original's.
    void set(const data::PictureTables& tables, uint16_t cameraFlags, uint32_t clock, uint16_t fraction = 0);

    // The slot's word, its two last the seed's low and high word; nothing past the table.
    std::optional<int16_t> word(int32_t index, uint32_t seed) const;

    const std::array<int16_t, data::kSceneSlots>& slots() const
    {
        return slots_;
    }

private:
    std::array<int16_t, data::kSceneSlots> slots_{};
};

// A model's colour words as its colour words and its parts' commands read them: its own colour table (and the file's
// bytes after it), the models' default colours or an object's state words, as little-endian bytes; a part's command
// moves them on.
struct ColourWords
{
    std::span<const uint8_t> bytes;

    // The word (sign-extended); nothing past the bytes.
    std::optional<int16_t> word(int32_t index) const;
    // Moved on by `words` words (past the end: empty).
    void moveOn(int32_t words);
};

// A colour word's slots read: what read past their tables (each counts once; the renderer reports them, the word read
// as 0).
struct SlotReads
{
    uint32_t pastColours = 0;
    uint32_t pastScene = 0;
};

// A colour word or a command's slot read: bit 15 the scene's slot (the low bits given), else the model's colour word.
int32_t readSlot(bool scene, int32_t index, const ColourWords& colours, const SceneSlots& slots, uint32_t seed,
                 SlotReads& reads);

// A face's colour word resolved: unindexed as it is; indexed (bit 15) the scene's slot with bit 14, else the model's
// colour word, its low 14 bits the index.
uint16_t resolveColour(uint16_t colour, const ColourWords& colours, const SceneSlots& slots, uint32_t seed,
                       SlotReads& reads);

// A resolved colour word's shade as the original reads it: the ramp, the brightness (0..0xF0), and whether it is
// drawn in the ramp's own index (self-lit or without a brightness: flat only).
struct ColourShade
{
    uint8_t ramp = 0;
    int16_t brightness = 0;
    bool own = false;
};

// Flat: the ramp the colour ramps hold for its low 5 bits; its own index when self-lit (bit 4) or without brightness
// bits (8..11, `<< 4`).
ColourShade flatShade(const data::PictureTables& tables, uint16_t colour);

// Lit by the sun: the ramp its low 5 bits; without brightness bits the default brightness and ramp of its low 4 bits.
ColourShade litShade(const data::PictureTables& tables, uint16_t colour);

// Whether a resolved face's colour is lit by the sun: bit 14 and the level of detail's lit flag.
inline bool colourLit(uint16_t colour, uint8_t levelFlags)
{
    return (colour & data::kModelColourScene) != 0 && (levelFlags & data::kModelLevelLit) != 0;
}

// The drawing's random generator: the seed's next value (seed * 0x15A4E35 + 1), its bits 16..30 times the range
// >> 15 (signed).
int32_t drawRandom(uint32_t& seed, int32_t range);

// The colour word a trail of the colour is shaded as (flat, Trail_draw): 7 and 15 a white, 12 and 9 the T key's
// smoke's two, 8 a grey; any other the colour itself.
inline uint16_t trailShade(uint8_t colour)
{
    switch (colour)
    {
    case 0xF:
    case 7:
        return 0xF0F;
    case 0xC:
        return 0xE04;
    case 9:
        return 0xE01;
    case 8:
        return 0xB0F;
    default:
        return colour;
    }
}

} // namespace reborn::scene
