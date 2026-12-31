// Built with exceptions, which the system's leaves are, only so that they pass through these functions to the
// scheduler: nothing here catches one or needs to be undone by one.
#include "SoundSpeaker.h"

#include <remconcoreapitarget.h>
#include <remconinterfaceselector.h>

#ifdef __clang__
// What the unwinding tables name by a number alone, named for the converter to E32 too.
extern "C"
{
    void __aeabi_unwind_cpp_pr0();
    void __aeabi_unwind_cpp_pr1();
}

[[gnu::used, gnu::retain]] static void (*const kUnwinders[2])() = {&__aeabi_unwind_cpp_pr0, &__aeabi_unwind_cpp_pr1};
#endif

namespace reborn::player
{

namespace
{
const TInt kTickUs = 100000;
const TInt kAgainTicks = 5; // before a stream lost is opened again
const TInt kMostTries = 20; // of a stream that never opened
const TInt kHoldTicks = 5;  // a volume key held: before its second step
const TInt kHeldEvery = 2;  // and between those after it

TInt RateOf(TInt rate)
{
    switch (rate)
    {
    case 8000:
        return TMdaAudioDataSettings::ESampleRate8000Hz;
    case 11025:
        return TMdaAudioDataSettings::ESampleRate11025Hz;
    case 16000:
        return TMdaAudioDataSettings::ESampleRate16000Hz;
    case 22050:
        return TMdaAudioDataSettings::ESampleRate22050Hz;
    case 44100:
        return TMdaAudioDataSettings::ESampleRate44100Hz;
    default:
        return TMdaAudioDataSettings::ESampleRate48000Hz;
    }
}
} // namespace

TInt Speaker::Start()
{
    tick_ = CPeriodic::New(CActive::EPriorityStandard);

    if (tick_ == nullptr)
    {
        return KErrNoMemory;
    }

    lostTicks_ = kAgainTicks; // at the first tick
    tick_->Start(1, kTickUs, TCallBack(&Tick, this));

    return KErrNone;
}

void Speaker::Failed(TInt error)
{
    if (openingKeys_)
    {
        openingKeys_ = EFalse;
        shared_.keysError = error;

        return;
    }

    Lost(error);
}

void Speaker::OpenL()
{
    settings_.iSampleRate = RateOf(shared_.rate);
    settings_.iChannels = TMdaAudioDataSettings::EChannelsMono;
    settings_.iVolume = 0;
    stream_ = CMdaAudioOutputStream::NewL(*this);
    stream_->Open(&settings_);
}

void Speaker::Shut()
{
    if (stream_ != nullptr)
    {
        closing_ = ETrue; // its last calls ask for nothing
        stream_->Stop();
        delete stream_;
        stream_ = nullptr;
        closing_ = EFalse;
    }
}

// The next samples, silence after them, into a part and to the system: the stream never stands for want of samples.
void Speaker::GiveL(TInt which)
{
    TInt16* const to = reinterpret_cast<TInt16*>(const_cast<TUint8*>(parts_[which].Ptr()));
    TUint taken = shared_.taken;
    const TUint drop = shared_.dropTo;

    if (static_cast<TInt>(drop - taken) > 0)
    {
        taken = drop;
        sounding_ = EFalse;
    }

    const TInt count = Min(static_cast<TInt>(shared_.put - taken), kSoundPart);

    for (TInt i = 0; i < count; ++i)
    {
        to[i] = shared_.ring[(taken + static_cast<TUint>(i)) & (kSoundRing - 1)];
    }

    Mem::FillZ(to + count, (kSoundPart - count) * static_cast<TInt>(sizeof(TInt16)));
    shared_.taken = taken + static_cast<TUint>(count);

    if (count < kSoundPart && sounding_)
    {
        ++shared_.gaps;
    }

    sounding_ = count == kSoundPart;
    shared_.given += count;
    parts_[which].SetLength(kSoundPart * static_cast<TInt>(sizeof(TInt16)));
    stream_->WriteL(parts_[which]);
}

void Speaker::Begin()
{
    next_ = 0;

    for (TInt i = 0; i < kSoundParts; ++i)
    {
        GiveL(i);
    }
}

void Speaker::Lost(TInt error)
{
    shared_.error = error;
    lost_ = ETrue;
    lostTicks_ = 0;
}

void Speaker::MaoscOpenComplete(TInt error)
{
    if (error != KErrNone)
    {
        Lost(error);
        return;
    }

    stream_->SetAudioPropertiesL(settings_.iSampleRate, settings_.iChannels);
    stream_->SetVolume(stream_->MaxVolume());
    ++shared_.opened;
    Begin();
}

// The parts are taken in the order they were given.
void Speaker::MaoscBufferCopied(TInt error, const TDesC8&)
{
    if (closing_ || lost_ || error == KErrUnderflow || error == KErrAbort) // the last two: MaoscPlayComplete's
    {
        return;
    }

    if (error != KErrNone)
    {
        Lost(error);
        return;
    }

    const TInt which = next_;

    next_ = (next_ + 1) % kSoundParts;
    GiveL(which);
}

void Speaker::MaoscPlayComplete(TInt error)
{
    if (closing_ || lost_)
    {
        return;
    }

    if (error == KErrUnderflow || error == KErrNone)
    {
        // A part came too late for the system: the stream stands, open, until the next.
        ++shared_.gaps;
        Begin();

        return;
    }

    Lost(error);
}

void Speaker::OpenKeysL()
{
    keys_ = CRemConInterfaceSelector::NewL();
    CRemConCoreApiTarget::NewL(*keys_, *this);
    keys_->OpenTargetL();
}

void Speaker::MrccatoCommand(TRemConCoreApiOperationId operation, TRemConCoreApiButtonAction action)
{
    const TInt step = operation == ERemConCoreApiVolumeUp ? 1 : operation == ERemConCoreApiVolumeDown ? -1 : 0;

    if (step == 0)
    {
        return;
    }

    if (action == ERemConCoreApiButtonRelease)
    {
        held_ = 0;
        return;
    }

    shared_.pressed += step;
    held_ = action == ERemConCoreApiButtonPress ? step : 0;
    heldTicks_ = 0;
}

TInt Speaker::Tick(TAny* any)
{
    static_cast<Speaker*>(any)->TickL();
    return KErrNone;
}

void Speaker::TickL()
{
    if (shared_.stop)
    {
        CActiveScheduler::Stop();
        return;
    }

    if (held_ != 0 && ++heldTicks_ >= kHoldTicks && (heldTicks_ - kHoldTicks) % kHeldEvery == 0)
    {
        shared_.pressed += held_;
    }

    if (lost_ && ++lostTicks_ >= kAgainTicks && (shared_.opened > 0 || tries_ < kMostTries))
    {
        // At the start; and another program's (a call), or an error: again after a while, while the flight lasts.
        ++tries_;
        lostTicks_ = 0;
        Shut();
        lost_ = EFalse;
        sounding_ = EFalse;
        OpenL();

        return;
    }

    if (shared_.keysError == KRequestPending)
    {
        openingKeys_ = ETrue;
        OpenKeysL();
        openingKeys_ = EFalse;
        shared_.keysError = KErrNone;
    }
}

} // namespace reborn::player
