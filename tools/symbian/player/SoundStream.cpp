#include "SoundStream.h"

#include "SoundSpeaker.h"

#include <e32base.h>
#include <remconinterfaceselector.h>

namespace reborn::player
{

namespace
{
const TInt kStack = 0x4000;
const TInt kHeapMost = 0x100000;
const TInt kEndUs = 2000000;
_LIT(kThreadName, "reborn-player-sound");

// What leaves in the speaker's calls (the system's sound refuses something) comes here.
class SpeakerScheduler : public CActiveScheduler
{
public:
    explicit SpeakerScheduler(Speaker& speaker) : speaker_(speaker) {}

private:
    void Error(TInt error) const
    {
        speaker_.Failed(error);
    }

    Speaker& speaker_;
};

TInt SoundMain(TAny* any)
{
    SoundShared& shared = *static_cast<SoundShared*>(any);
    CTrapCleanup* const cleanup = CTrapCleanup::New();
    Speaker* const speaker = new Speaker(shared);
    SpeakerScheduler* const scheduler = speaker != nullptr ? new SpeakerScheduler(*speaker) : nullptr;
    TInt error = KErrNoMemory;

    if (cleanup != nullptr && scheduler != nullptr)
    {
        CActiveScheduler::Install(scheduler);
        error = speaker->Start();

        if (error == KErrNone)
        {
            CActiveScheduler::Start();
        }
    }

    if (error != KErrNone)
    {
        shared.error = error;
    }

    delete speaker;
    delete scheduler;
    delete cleanup;

    return error;
}
} // namespace

// Here, for a destructor of a class with bases needs more than the tables SoundSpeaker.cpp is built with.
Speaker::~Speaker()
{
    Shut();
    delete keys_;
    delete tick_;
}

TInt SoundStream::Open(TInt rate)
{
    Close();
    shared_ = static_cast<SoundShared*>(User::AllocZ(sizeof(SoundShared)));

    if (shared_ == nullptr)
    {
        return KErrNoMemory;
    }

    shared_->rate = rate;
    shared_->keysError = KRequestPending;
    given_ = 0;

    // A name of its own each time: one that ended may still be known by its old one.
    static TInt made = 0;
    TBuf<KMaxName> name(kThreadName);

    name.AppendNum(++made);

    const TInt error = thread_.Create(name, SoundMain, kStack, KMinHeapSize, kHeapMost, shared_, EOwnerProcess);

    if (error != KErrNone)
    {
        User::Free(shared_);
        shared_ = nullptr;

        return error;
    }

    thread_.SetPriority(EPriorityMuchMore); // little work, but always at once
    thread_.Resume();

    return KErrNone;
}

TInt SoundStream::Close()
{
    if (shared_ == nullptr)
    {
        return KErrNone;
    }

    shared_->stop = ETrue;

    TRequestStatus ended;

    thread_.Logon(ended);

    RTimer timer;
    TRequestStatus late;
    TBool ends = EFalse;

    if (timer.CreateLocal() == KErrNone)
    {
        timer.After(late, kEndUs);
        User::WaitForRequest(ended, late);
        ends = ended != KRequestPending;

        if (ends)
        {
            timer.Cancel();
            User::WaitForRequest(late);
        }

        timer.Close();
    }

    if (!ends)
    {
        thread_.Kill(KErrTimedOut); // the system's sound hangs: the game goes on
        User::WaitForRequest(ended);
    }

    const TInt reason = thread_.ExitType() == EExitPanic ? KErrDied : thread_.ExitReason();

    thread_.Close();
    User::Free(shared_);
    shared_ = nullptr;

    return reason;
}

void SoundStream::Put(const TInt16* samples, TInt count)
{
    if (shared_ == nullptr)
    {
        return;
    }

    const TUint put = shared_->put;
    const TInt room = kSoundRing - static_cast<TInt>(put - shared_->taken);
    const TInt all = Min(count, room);

    for (TInt i = 0; i < all; ++i)
    {
        shared_->ring[(put + static_cast<TUint>(i)) & (kSoundRing - 1)] = samples[i];
    }

    shared_->put = put + static_cast<TUint>(Max(all, 0));
}

TInt SoundStream::Queued() const
{
    if (shared_ == nullptr)
    {
        return 0;
    }

    const TUint taken = shared_->taken;
    const TUint drop = shared_->dropTo;

    return static_cast<TInt>(shared_->put - (static_cast<TInt>(drop - taken) > 0 ? drop : taken));
}

void SoundStream::Clear()
{
    if (shared_ != nullptr)
    {
        shared_->dropTo = shared_->put;
    }
}

TInt SoundStream::Gaps() const
{
    return shared_ != nullptr ? shared_->gaps : 0;
}

TInt SoundStream::Steps()
{
    if (shared_ == nullptr)
    {
        return 0;
    }

    const TInt pressed = shared_->pressed;
    const TInt steps = pressed - given_;

    given_ = pressed;

    return steps;
}

TInt SoundStream::KeysError() const
{
    return shared_ != nullptr ? shared_->keysError : KErrNone;
}

TInt SoundStream::Error() const
{
    return shared_ != nullptr ? shared_->error : KErrNone;
}

TInt SoundStream::Opened() const
{
    return shared_ != nullptr ? shared_->opened : 0;
}

TInt SoundStream::Given() const
{
    return shared_ != nullptr ? shared_->given : 0;
}

} // namespace reborn::player
