// What the steps ask of the sound, in their order (.claude/docs/sim.md "The sound's requests"): a sound queued by its
// number as the original queues one (the gear, the flaps, the air brake, the drag chute, the touchdown, the
// weapons, the decoys, the hits, the crash) and the sound key (Ctrl+S). The simulation only writes them; the sound
// (audio) reads those it has not read yet. Nothing the steps compute reads them, so no trace depends on them.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::sim
{

struct SoundRequest
{
    // The sound by its number (data's kSoundCount), or kSoundKey.
    uint8_t sound = 0;
    // The sound's samples shifted right by this when mixed (quieter): the hits' halvings, else 0.
    uint8_t shift = 0;
};

class SoundRequests
{
public:
    // The latest requests kept: a reader that falls further behind loses the oldest.
    static constexpr size_t kSlots = 64;
    static constexpr uint8_t kSoundKey = 0xFF;

    void queue(uint8_t sound, uint8_t shift = 0)
    {
        slots_[written_ % kSlots] = {sound, shift};
        ++written_;
    }

    void soundKey()
    {
        queue(kSoundKey);
    }

    // The requests written since the flight began (the next one's number).
    uint32_t written() const
    {
        return written_;
    }

    // Request `number` (from written() - kSlots up to written() - 1).
    SoundRequest at(uint32_t number) const
    {
        return slots_[number % kSlots];
    }

private:
    std::array<SoundRequest, kSlots> slots_{};
    uint32_t written_ = 0;
};

// The sounds the steps queue, by their number (data's sounds).
enum QueuedSound : uint8_t
{
    kSoundGear = 5,
    kSoundFlaps = 6,
    kSoundAirbrake = 7,
    kSoundChute = 8,
    kSoundTouchdown = 9,
    kSoundSmallHit = 14,   // a shell's or a rocket's hit, an aircraft's crash
    kSoundMissileHit = 15, // a missile's at an aircraft
    kSoundBlast = 16,      // a bomb's
};

} // namespace reborn::sim
