// The thread behind SoundStream (.claude/docs/player.md "The sound"): the system's stream that plays the ring, and the
// phone's volume keys, which come to a program only through the remote control's interface. Symbian's headers only.
#pragma once

#include <e32base.h>
#include <mda/common/audio.h>
#include <mdaaudiooutputstream.h>
#include <remconcoreapitargetobserver.h>

class CRemConCoreApiTarget;
class CRemConInterfaceSelector;

namespace reborn::player
{

const TInt kSoundRing = 1 << 14; // samples
const TInt kSoundPart = 512;     // given to the system at once
const TInt kSoundParts = 2;      // waiting there

// Between the two threads, each number written by one of them (the phones have one processor).
struct SoundShared
{
    TInt rate;
    volatile TUint put;    // all the samples ever put
    volatile TUint dropTo; // those before are not played
    volatile TBool stop;
    volatile TUint taken; // the speaker's side from here on
    volatile TInt gaps;
    volatile TInt error;
    volatile TInt opened;
    volatile TInt given;
    volatile TInt pressed;   // the volume keys: up less down
    volatile TInt keysError; // of their interface; KRequestPending: not asked yet
    TInt16 ring[kSoundRing];
};

// Every call that may leave is made under the scheduler, which gives the error to Failed: neither compiler's TRAP is
// used, for compiler B's asks the system for functions that the E7, the X7, the N8 and the E6 have not, and a program
// that names one does not start there.
class Speaker : public CBase, public MMdaAudioOutputStreamCallback, public MRemConCoreApiTargetObserver
{
public:
    explicit Speaker(SoundShared& shared) : shared_(shared) {}
    ~Speaker();

    TInt Start();
    void Failed(TInt error);

private:
    void OpenL();
    void Shut();
    void Begin();
    void GiveL(TInt which);
    void Lost(TInt error);
    void OpenKeysL();
    static TInt Tick(TAny* any);
    void TickL();

    void MaoscOpenComplete(TInt error);
    void MaoscBufferCopied(TInt error, const TDesC8& part);
    void MaoscPlayComplete(TInt error);
    void MrccatoCommand(TRemConCoreApiOperationId operation, TRemConCoreApiButtonAction action);

    SoundShared& shared_;
    CPeriodic* tick_ = nullptr;
    CMdaAudioOutputStream* stream_ = nullptr;
    CRemConInterfaceSelector* keys_ = nullptr; // it owns its target
    TMdaAudioDataSettings settings_;
    TBuf8<kSoundPart * 2> parts_[kSoundParts];
    TInt next_ = 0;
    TInt lostTicks_ = 0;
    TInt tries_ = 0;
    TInt held_ = 0; // the volume key held: 1 up, -1 down
    TInt heldTicks_ = 0;
    TBool sounding_ = EFalse; // the last part was full
    TBool lost_ = ETrue;      // at first: the tick opens it
    TBool closing_ = EFalse;
    TBool openingKeys_ = EFalse;
};

} // namespace reborn::player
