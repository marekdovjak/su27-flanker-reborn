// Read by Visual Studio's IntelliSense alone, before the SDK's gcce.h (Symbian.props); no build includes it. Two things
// in the SDK's own headers that GCC accepts and this engine calls errors: the exception specification of gcce.h's
// operator new (536), and an #endif at the end of gdi.h whose #if it says is missing (36).
#pragma diag_suppress 536
#pragma diag_suppress 36
