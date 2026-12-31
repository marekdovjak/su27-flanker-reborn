// The phone's sound (.claude/docs/player.md "The sound"): one channel of 16-bit samples, played by the system's stream
// in a thread of its own (SoundSpeaker.h), for its calls come only through a thread's active scheduler. The flight's
// thread puts samples into a ring; the stream takes them a small part at a time. Symbian's headers only, as
// AppWindow.h.
#pragma once

#include <e32std.h>

namespace reborn::player
{

struct SoundShared;

class SoundStream
{
public:
    ~SoundStream()
    {
        Close();
    }

    // So many samples a second (8,000 to 48,000, the system's rates). KErrNone: the thread runs; the stream itself
    // opens a moment later, and a phone that refuses it (or gives the sound to a call) is asked again.
    TInt Open(TInt rate);
    // KErrNone: its thread ended as asked.
    TInt Close();

    TBool IsOpen() const
    {
        return shared_ != nullptr;
    }

    // Samples at the end; those there is no room for are dropped.
    void Put(const TInt16* samples, TInt count);
    // Put and not yet given to the system.
    TInt Queued() const;
    // What was put and not given yet dropped.
    void Clear();
    // How often there was nothing to give in the middle of a sound.
    TInt Gaps() const;
    // The phone's volume keys pressed since this was asked last, up less down, and the error of their interface.
    TInt Steps();
    TInt KeysError() const;
    // The system's last error, how often the stream was opened and the samples given to it, for the log.
    TInt Error() const;
    TInt Opened() const;
    TInt Given() const;

private:
    SoundShared* shared_ = nullptr;
    TInt given_ = 0; // of the keys' steps
    RThread thread_;
};

} // namespace reborn::player
