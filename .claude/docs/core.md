# core

## Overview

The library under every other one: the types and what the portable code assumes of a platform, and the x86 integer
layer, the original's integer arithmetic as its 32-bit x86 code computes it. Planned: the fixed-point math (sine,
atan2, square root, products with shifts) with the original's results, the original's random number generators,
log and asserts, byte copying for the file structs, small containers. State (M1 step 2): the types and the x86
layer, header only, so the target is still an interface library (`build.md`).

## Scope

Owns: `src/core/`, its rules of arithmetic, its tests. Does not own: the rules every portable library keeps
(`architecture.md` "The language and the rules of the code", `.claude/rules/core-code.md`), the build (`build.md`),
the gate (`verification.md`).

## Key Files

- `src/core/Types.h` — the fixed-width types in `reborn::core` and the platform's assumptions as `static_assert`s.
- `src/core/X86.h` — the x86 integer layer (`reborn::core::x86`).
- `src/core/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/core/X86Tests.cpp` — the layer at its limits, on every platform.
- `tests/unit/core/X86CpuTests.cpp`, `tests/unit/core/X86Cpu.asm` — the layer against the CPU's own instructions
  (Windows x64, MSVC).

## What every platform must be

`src/core/Types.h` stops the build where one does not hold: little-endian (the original's files are read without
swapping), 8-bit bytes, a 32-bit `int` (the layer relies on the integer promotions of 8 and 16-bit values into it),
`float` and `double` in IEEE 754 single and double precision. Two's complement and the arithmetic `>>` of negative
numbers are C++20's own.

## The x86 integer layer

The original is 32-bit x86 code: its integer operations wrap, its shifts mask their count, its divisions fault. The
same written in C++ would be undefined behaviour (signed overflow, a shift by the width or more, `INT_MIN / -1`) or
differ (the promotion of 8 and 16-bit values). The layer does each operation as the CPU does, with no undefined
behaviour, as `constexpr` functions of `reborn::core::x86`. The simulation's integer arithmetic goes through it
wherever the plain C++ could differ (`core-code.md`). These are the CPU's rules (Intel's manual), checked against the
CPU by the tests; not facts about the original.

| Function | The instruction | What it does |
|---|---|---|
| `add`, `sub`, `neg`, `mul` | `add`, `sub`, `neg`, `imul` (two and three operands), the low half of `mul` | wrap at the register's width; 8, 16, 32 and 64-bit values (64-bit: the compiled code's pairs of registers) |
| `mulWide`, `mulWideUnsigned` | `imul r/m32`, `mul r/m32` | the whole product in `edx:eax` as one 64-bit value |
| `low32`, `high32`, `join64` | | `eax` and `edx` of a 64-bit value, and back |
| `shl`, `shr`, `sar` | `shl`/`sal`, `shr`, `sar` | the count masked to 5 bits (`count & 31`) also for 8 and 16-bit registers: a masked count of the width or more empties the register (`sar`: fills it with the sign); 32 is a count of 0 |
| `rol`, `ror` | `rol`, `ror` | the count masked to 5 bits, then taken modulo the width |
| `shld`, `shrd` | `shld`, `shrd` (32-bit) | the count masked to 5 bits; 0 leaves the destination; `shrd(low32(p), high32(p), n)` is the low half of a product shifted right, the fixed-point idiom |
| `idiv`, `div` | `idiv`, `div` of `ax`, `dx:ax`, `edx:eax` | the quotient truncated toward zero, the remainder with the dividend's sign; the faults reported |

- **Division faults**: a divisor of 0 (`DivisionFault::DivideByZero`) and a quotient that does not fit the register
  (`QuotientTooLarge`: `INT_MIN / -1`, and any double-width dividend too large for its divisor). Windows reports the
  two as different exceptions (`STATUS_INTEGER_DIVIDE_BY_ZERO`, `STATUS_INTEGER_OVERFLOW`; **verified** 2026-12-18 by
  the CPU tests). The layer only reports a fault, with quotient and remainder 0; what the original does after one is
  not known yet, so the caller decides once it is.
- The flags (carry, overflow, ...) are not modelled: none of the original's computations has been seen to need them.
  A function that needs one gets it then.
- The value types are those of the registers: `int8_t` to `uint32_t` (`Register`), for `add`, `sub`, `neg`, `mul`
  also `int64_t` and `uint64_t`. Signed and unsigned give the same bits; `sar` treats the bits as signed, `shr` as
  unsigned, whatever the type.
- **`int32_t` is not always `int`**: with GCC for Symbian (compiler A) it is `long`, so a plain `int` is no
  `Register` there. The type of `add`, `sub`, `mul` is their first operand's and the second converts to it
  (`add(x, 1)` works everywhere); `idiv` and `div` take their type from the divisor, which must be of a register
  type (`idiv(d, int32_t{0})`, not `idiv(d, 0)`). The desktop compilers cannot see such a mistake (there
  `int32_t` is `int`); A's build does (`build.md` "Building for Symbian").

## Tests

- `tests/unit/core/X86Tests.cpp`, everywhere: each operation at the limits (the extremes, the counts 0, 31, 32, 33,
  -1, 255, the faults of every width), and a few `static_assert`s that the layer works at compile time.
- `tests/unit/core/X86CpuTests.cpp`, Windows x64 with MSVC: the same operations run by the CPU itself
  (`X86Cpu.asm`, MASM): the 8 and 16-bit shifts and rotates over every value and the counts 0..63; 32-bit shifts,
  rotates, `shld` and `shrd`, and every division, on values near the limits more often than chance would give them,
  from a fixed random sequence. The faults are caught as the CPU raises them (structured
  exceptions). A deliberate fault in the layer (a count masked to 6 bits, a quotient one too large accepted) fails
  them with hundreds of differences.
- The same portable tests run on Symbian, built with both compilers (`build.md` "Building for Symbian").
- Part of M1's gate (`verification.md` "The gate by stage").
