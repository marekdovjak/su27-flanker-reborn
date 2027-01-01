// A flight's sound on the phone (.claude/docs/player.md "The sound"): the game's sounds and the engine's tables read,
// audio's FlightSound fed after each frame of the simulation, its samples made 16 bits at the volume asked for, which
// the phone's keys change, and given to the Symbian part's stream (Screen::soundOpen ...). Portable.

#include "PlayerBridge.h"

#include "audio/FlightSound.h"
#include "audio/SoundBank.h"
#include "audio/SoundOutput.h"
#include "data/ProgramSettings.h"
#include "data/Sound.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace reborn::bridge
{
class FolderFiles;
struct Io;
} // namespace reborn::bridge

namespace reborn::sim
{
class World;
}

namespace reborn::player
{

// The volume so many presses of the phone's keys louder (quieter when below 0): about 4 dB each, whole at the top,
// nothing at the bottom.
uint32_t volumeAfter(uint32_t percent, int steps);

class PlayerSound final : public audio::SoundOutput
{
public:
    // What the modern style plays at on a phone: twice the game's own rate.
    static constexpr uint32_t kRate = 22050;

    PlayerSound(bridge::Io& io, Screen& screen) : io_(io), screen_(screen) {}
    PlayerSound(const PlayerSound&) = delete;
    PlayerSound& operator=(const PlayerSound&) = delete;

    ~PlayerSound() override
    {
        end();
    }

    // The sound as the settings ask; what cannot be had is logged and the flight goes on silent.
    void start(const data::ProgramSettings& settings, bridge::FolderFiles& files, const sim::World& world);
    // After each frame of the simulation.
    void frame(const sim::World& world);
    // The flight left and come back to: the stream closed meanwhile, for who is in front; what was not heard is
    // dropped.
    void pause();
    void resume();
    // Its thread ended and the flight's sound told in the log.
    void end();

    // The volume the phone's keys set, %; none: they did not.
    std::optional<uint32_t> volumeSet() const
    {
        return volumeSet_ ? std::optional<uint32_t>(volume_) : std::nullopt;
    }

    // For audio's styles.
    uint32_t deviceRate() const override
    {
        return kRate;
    }

    bool start(audio::SampleFormat format, uint32_t rate) override;
    void put(std::span<const uint8_t> bytes) override;
    uint32_t queuedBytes() const override;
    void clear() override;
    uint32_t gaps() const override;
    uint32_t now() const override;

private:
    void read(bridge::FolderFiles& files, const sim::World& world);

    bridge::Io& io_;
    Screen& screen_;
    audio::SoundBank bank_;
    data::SoundTables tables_;
    audio::FlightSound sound_;
    audio::SampleFormat format_ = audio::SampleFormat::Unsigned8;
    uint32_t rate_ = kRate;
    uint32_t volume_ = 100; // %
    bool volumeSet_ = false;
    size_t had_ = 0; // of the game's sounds
    size_t bytes_ = 0;
    bool open_ = false;
    bool playing_ = false;
};

} // namespace reborn::player
