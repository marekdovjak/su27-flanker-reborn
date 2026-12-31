// The sound of a flight (.claude/docs/audio.md "The sound of a flight"): the style chosen at the start (off, the
// original's, the modern), fed after each simulation frame from what the simulation exposes (FlightState, the steps'
// requests in their order) and at each refresh of the display; the window's pause. It reads the world, never writes
// it: no trace depends on the sound.
#pragma once

#include "audio/ModernSound.h"
#include "audio/OriginalSound.h"
#include "audio/SoundBank.h"
#include "audio/SoundOutput.h"
#include "core/Types.h"
#include "data/Sound.h"

#include <cstdint>

namespace reborn::sim
{
class World;
}

namespace reborn::audio
{

enum class SoundStyle : uint8_t
{
    Off,
    Original, // the original's stream: 11,025 a second, 8 bits, its mixer bit for bit
    Modern,   // the same sounds at the device's rate, smooth (the default)
};

struct SoundSettings
{
    SoundStyle style = SoundStyle::Modern;
    ModernSound::Settings modern;
};

class FlightSound
{
public:
    // The style started on its output (kept by the caller), the flight's sound on with the engine from the world's
    // latest request on. False when the output cannot be had: then the flight is silent.
    bool start(const SoundSettings& settings, const SoundBank& bank, const data::SoundTables& tables,
               SoundOutput& output, const sim::World& world);

    // After a simulation frame: the steps' requests in their order, then the frame's state.
    void frame(const sim::World& world);
    // At each refresh of the display.
    void refresh();
    // The window left and back.
    void pause();
    void resume();

    SoundStyle style() const
    {
        return style_;
    }

    const SoundSwitches& switches() const;

    uint32_t requestsLost() const
    {
        return reader_.lost();
    }

private:
    SoundStyle style_ = SoundStyle::Off;
    OriginalSound original_;
    ModernSound modern_;
    RequestReader reader_;
};

} // namespace reborn::audio
