reborn_add_library(audio PICTURE_FLOATS
  DEPENDS core data sim
  SOURCES SampleRoutines.h SampleRoutines.cpp SoundBank.h SoundBank.cpp SoundOutput.h OriginalSound.h OriginalSound.cpp
    ModernSound.h ModernSound.cpp FlightSound.h FlightSound.cpp SoundRecording.h SoundRecording.cpp
)
