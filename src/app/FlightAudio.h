// The sound of a flight in the window (.claude/docs/app.md "The sound"): the game's sounds and the engine's tables
// read, the platform's sound stream opened (SDL's dummy driver for a hidden window: the tests never play to the
// speakers), audio's FlightSound fed after each simulation frame and at each refresh, paused with the flight.
#pragma once

#include "app/CommandLine.h"
#include "app/Flight.h"
#include "audio/FlightSound.h"
#include "audio/SoundBank.h"
#include "data/ProgramSettings.h"
#include "data/Sound.h"
#include "platform/Platform.h"

namespace reborn::sim
{
class World;
}

namespace reborn::app
{

class FlightAudio
{
public:
    FlightAudio() = default;
    FlightAudio(const FlightAudio&) = delete;
    FlightAudio& operator=(const FlightAudio&) = delete;
    ~FlightAudio();

    // The sound as the settings ask (nothing when off); what cannot be had is logged and the flight goes on silent.
    void start(const Options& options, const data::ProgramSettings& settings, FolderFiles& files,
               const sim::World& world);
    void frame(const sim::World& world);
    void refresh();
    void pause();
    void resume();
    void stop();

private:
    // The platform's stream as audio's output.
    class Output final : public audio::SoundOutput
    {
    public:
        uint32_t deviceRate() const override;
        bool start(audio::SampleFormat format, uint32_t rate) override;
        void put(std::span<const uint8_t> bytes) override;
        uint32_t queuedBytes() const override;
        void clear() override;

        platform::AudioStream stream;
    };

    Output output_;
    audio::SoundBank bank_;
    data::SoundTables tables_;
    audio::FlightSound sound_;
    bool started_ = false; // the platform's sound started
    bool playing_ = false; // the sound runs
};

} // namespace reborn::app
