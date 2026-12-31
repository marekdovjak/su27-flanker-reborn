// A float to a 64-bit integer for compiler B: its runtime has the double's conversion alone, and Clang turns a cast
// by a double back into this one (build.md "Traps"). A float is a double exactly, so the number is the same. Compiler A
// has it in its own library.
extern "C" long long __aeabi_d2lz(double value);

extern "C" long long __aeabi_f2lz(float value);

extern "C" long long __aeabi_f2lz(float value)
{
    return __aeabi_d2lz(static_cast<double>(value));
}
