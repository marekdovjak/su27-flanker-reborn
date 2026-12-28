# core

## Overview

The library under every other one: the types and what the portable code assumes of a platform, and the x86 integer
layer, the original's integer arithmetic as its 32-bit x86 code computes it, the original's fixed-point math, its
random number generators and its pose math. Planned: log and asserts, byte copying for the file structs, small
containers. State (M3): the types, the x86 layer, the fixed-point math, the generators and the pose math, header
only, so the target is still an interface library (`build.md`).

## Scope

Owns: `src/core/`, its rules of arithmetic, its tests. Does not own: the rules every portable library keeps
(`architecture.md` "The language and the rules of the code", `.claude/rules/core-code.md`), the build (`build.md`),
the gate (`verification.md`).

## Key Files

- `src/core/Types.h` — the fixed-width types in `reborn::core`, the platform's assumptions as `static_assert`s and
  `REBORN_PACKED`, the attribute of a file record (`architecture.md` "Data").
- `src/core/X86.h` — the x86 integer layer (`reborn::core::x86`).
- `src/core/FixedMath.h` — the original's fixed-point math (`reborn::core::fixed`).
- `src/core/Random.h` — the original's random generators (`reborn::core::random`).
- `src/core/Pose.h` — the original's pose math, short and fine (`reborn::core::fixed`).
- `src/core/Bytes.h` — many bytes at once for the drawing's inner loops ("Bytes").
- `src/core/CMakeLists.txt` — the target (`build.md`).
- `tests/unit/core/X86Tests.cpp` — the layer at its limits, on every platform.
- `tests/unit/core/X86CpuTests.cpp`, `tests/unit/core/X86Cpu.asm` — the layer against the CPU's own instructions
  (Windows x64, MSVC).
- `tests/unit/core/FixedMathTests.cpp` — the fixed-point math at its limits and on tables made by the test.
- `tests/unit/core/RandomTests.cpp`, `tests/unit/core/PoseTests.cpp` — the generators and the pose math on known
  values, on every platform.
- `tests/unit/fsimcode/` — the fixed-point math (`FixedMathOriginalTests.cpp`), the generators and the pose math
  (`RandomPoseOriginalTests.cpp`) against the original's own routines (Windows x86, MSVC, with the game); the
  harness that runs them (`OriginalImage`, `OriginalCall.asm`) also serves `data`'s comparisons (`pictures.md`
  "Tests").

## What every platform must be

`src/core/Types.h` stops the build where one does not hold: little-endian (the original's files are read without
swapping), 8-bit bytes, a 32-bit `int` (the layer relies on the integer promotions of 8 and 16-bit values into it),
`float` and `double` in IEEE 754 single and double precision. Two's complement and the arithmetic `>>` of negative
numbers are C++20's own.

## Bytes

`src/core/Bytes.h` (`reborn::core`), for the loops a phone's processor spends its time in; nothing of the simulation
uses it:

- `copyBytes`, `setBytes`: the compiler's own copy and fill (GCC and Clang take the system's for a long one), a loop
  with MSVC; the portable libraries have no `<cstring>` (`architecture.md` "The language and the rules of the code").
- `onWord`, `wordAt`, `putWord`: whether an address lies on four bytes, and a 32-bit word read and written there. Only
  on such an address: the ARM11 of the phones is built for without unaligned access.
- `readSoon`: a hint that an address is read soon (nothing with MSVC).

Tested through the loops that use them (`tests/unit/render/`: the fill modes, the small picture by words and by bytes).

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

## The fixed-point math

The original's own math routines, as `constexpr` functions of `reborn::core::fixed` built on the x86 layer, with
the same results bit for bit (**verified** 2026-12-18: every one compared with the original's routine; "Tests"
below). The facts below are the original's behaviour (**verified** by that comparison).

- **Angles** are binary: `0x1000` is a quarter turn, `0x4000` a whole one. **Fractions** are 1.14 (`0x4000` is 1)
  unless the name says 12.
- **The tables**: a quarter of the sine in 256 steps of 16 angle units (258 entries, the last two `0x4000`) and the
  arctangent of 0 to 1 in 256 steps (257 entries, the last `0x800`, 45 degrees), unsigned 16-bit values. They are
  not exactly a formula, so `data` reads them from the player's `FSIM.LBB` (`data.md` "FSIM.LBB as data") and
  `core` takes them as `TrigTables`.

| Function | What it computes |
|---|---|
| `sine`, `cosine` | the angle's low 16 bits sign-extended; the second and fourth quarters mirrored (`0x2000 - a`), the entry `(a & 0x1FF0) >> 4` and the next one interpolated by the low 4 bits (`(next - entry) * (a & 15) >> 4`, the shift logical), negated in the second half (bit `0x2000`). Only the low 14 bits count. `cosine` adds `0x1000` in 16 bits first |
| `arctangent(y, x)` | the low 16 bits of each; -32768 is taken as -32767; magnitudes, the smaller divided by the larger as a 16-bit fraction (`div` of `smaller << 16`), its high byte the entry, its low byte the interpolation, but only with the **low byte** of the two entries' difference; then the octant from the signs and the swap. Equal magnitudes give `0x800` without the table, (0, 0) gives 0. A 16-bit angle, sign-extended |
| `mulShift14`, `mulShift12` | the low 32 bits of `a * b`, shifted right arithmetically |
| `mulShift14Wide` | the whole 64-bit product shifted right by 14, its low 32 bits |
| `divShift14Short`, `divShift12Short` | the low 32 bits of `a << 14` (`<< 12`) divided by the low 16 bits of `b` (`idiv` of `dx:ax`): a 16-bit quotient, sign-extended; faults when it does not fit |
| `divShift14Wide`, `divShift14WideShortDivisor` | `a * 0x4000` as 64 bits divided by `b` (32 bits, or its low 16 sign-extended); faults as `idiv` |
| `mulDivShort`, `mulDiv` | `a * b / c`: of the low 16 bits each, quotient in 16 bits; or with the 64-bit product, quotient in 32 bits |
| `approxLength2`, `approxLength3` | no root: the longest + the middle / 3 (+ the shortest / 4, a logical shift). Magnitudes by `neg` (-2^31 stays negative and sorts as the smallest); the thirds divide the bits as unsigned |
| `squareRoot` | Newton's steps from `2^(bsr / 2)`, `g = (g + v / g) / 2`, until the step's change `v / g - g` is 0 or its low 16 bits are 1; the result is the guess's low 16 bits. It can round up (`squareRoot(3)` is 2) |
| `length2`, `length` | the root of the sum of squares, the sum's low 32 bits |
| `dot14` | the dot product of two 16-bit vectors, its low 32 bits shifted right by 14 |
| `normalize` | the largest magnitude (signed 16-bit compares) brought into `0x2000..0x3FFF` by shifting the components (right once, or left), each component times `0x4000` divided by the shifted length (16-bit `idiv`); returns the length before, shifted back. A largest magnitude of 0 or less sets only `x` to `0x4000` and returns it |
| `lowestSetBit`, `highestSetBit` | `bsf`, `bsr`; -1 for 0 |
| `tableValue(pairs, count, x)` | a table of 16-bit pairs (x, value), x rising: the first value at or below the first x, the last at or above the last x, else the straight line from the pair below (found by halves), the product and the quotient in 32 bits, the sum in 16; two pairs with the same x around x divide by 0, where the original faults: here the lower value. The engine's sound, the needles, the joystick's throttle (**verified** against the original's routine, `audio.md` "Tests") |

A division that faults returns its `DivisionFault` and 0, as the x86 layer does; where the original calls one that
can fault, the caller decides once its behaviour is known.

## The random generators

`src/core/Random.h`, `reborn::core::random`: the original's two generators, the same bits on every platform
(**verified** 2026-12-19: compared with the original's routines over the start of their sequences, "Tests" below).
Both are one linear congruential step on a 32-bit state of their own, `state * 0x15A4E35 + 1` wrapping (`nextState`).

| Class | The original's use | What a step gives |
|---|---|---|
| `SimRandom` | the simulation's generator, the trace's `random.sim`: seeded with the mission head's stamp when the head is applied; the AI, the hits, the effects, the air defence draw from it (**read**) | `draw(range)`: the state stepped, then `((state >> 16) & 0x7FFF) * (range & 0xFFFF) >> 15`, so `0..range-1`; only the range's low 16 bits count (a range of `0x10000` gives 0), the state steps all the same |
| `CloudRandom` | the clouds' generator, the trace's `random.clouds`: seeded with the flight and stepped only while the cloud layer is made (**read**) | `next()`: the new state, whole |

The drawing has a generator of its own (`architecture.md` "The simulation and the picture"); it belongs to the
renderer, not here.

## The pose math

`src/core/Pose.h`, `reborn::core::fixed`: the original's routines on axes and poses, with the same results bit for
bit (**verified** 2026-12-19 by the comparison with each routine, "Tests" below); the facts below are the original's
behaviour, verified by that comparison unless marked.

- **Axes** are three rows (`Axes`, `std::array<Vector3s, 3>`): axis 0 the nose, axis 1 up, axis 2 the wing, each
  where the inner frame's axis points in the outer one, 1.14. A **pose** (`Pose`) is the axes and a 32-bit position;
  a vector v of the inner frame is `axis[0] * v.x + axis[1] * v.y + axis[2] * v.z` (+ the position) in the outer one.
  The original's record of a pose is 0x1E bytes, the position at 0x12 (packed).
- **The fine form** (`Vector3i`, `AxesFine`, `PoseFine`): everything `<< 3` in 32 bits, so the axes 1.17 (`0x20000`
  is 1) and the position in 1/8 unit; an object keeps both forms, the player's 128 Hz step works in the fine one
  (**read**).
- The original's routines write into places their callers give, some component by component (the fine cross
  product, the transposes, the inverse): with the result in an argument's place they would give other values
  (**read**). Here they take and return values; where `sim` uses them, it checks that the original passes distinct
  places.

| Function | What it computes |
|---|---|
| `turnHeading`, `turnPitch`, `turnRoll` | the two other axes turned about axis 1, 2, 0 by an angle (its low 16 bits): with `s`, `c` the sine and cosine (16-bit), heading `axis0 = c*axis0 - s*axis2`, `axis2 = c*axis2 + s*axis0`; pitch `axis0 = c*axis0 + s*axis1`, `axis1 = c*axis1 - s*axis0`; roll `axis1 = c*axis1 + s*axis2`, `axis2 = c*axis2 - s*axis1`; each product `>> 14`, the sums in 16 bits. The fine ones take `s << 3`, `c << 3`, each product by `mulShift17Wide`, the sums in 32 bits |
| `axesFromAngles`, `axesFineFromAngles` | the identity turned by the heading, the pitch, then the roll: how the original places an object (both forms) |
| `toOuter(Axes, Vector3s)`, `toOuter(Pose, Vector3s)` | the three products summed in 32 bits (wrapping), `>> 14`; cut to 16 bits, or the position added (32 bits) |
| `toOuter(Axes, Vector3i)`, `toOuter(Pose, Vector3i)` | the products summed in 64 bits, the low 32 bits of the sum `>> 14`, the position added (wrapping) |
| `toInner` | each axis' `dot14` with the vector: into the inner frame |
| `cross14` | each component's difference of products in 32 bits, `>> 14`, its low 16 bits |
| `transpose` | the rows made columns (both forms) |
| `compose(outer, inner)` | the inner pose's position through the outer pose (64-bit), its axes through the outer axes (32-bit sums) |
| `invertRigid` | for square axes of length 1: the axes transposed, position `-(axis_i . position)`, each product `>> 14` on its own (`mulShift14Wide`), the three summed in 32 bits |
| `invert` | any pose, the camera's (`render-classic.md` "The camera"): the 3 x 3 matrix inverted by its cofactors: the determinant the six triple products `(a * b >> 14) * c >> 14` summed in 16 bits, `k = 0x10000000 / determinant` (32-bit `idiv`) kept in 16 bits, each component a cofactor (two products' difference in 16 bits) times `k >> 14` in 16 bits, the position `-(the inverse's columns . position)` in 32-bit products with **no shift**: 0x4000 times too large (the original's slip, kept). A determinant of 0 faults before anything is made |
| `lookAlong` | the axes of a camera looking along a direction (the original's `Camera_lookAlong` without its position and inverse): axis 2 the direction (flag 1: normalised), axis 1 the up (flag 2: normalised, less its part along axis 2: `dot14` in 16 bits times axis 2 `>> 14`, subtracted in 16 bits, normalised again; else the axis 1 kept), axis 0 = `cross14(axis1, axis2)`. The renderer's camera and the outside view use it (**verified** 2026-12-20 through the camera's, `render-classic.md`) |
| `orthonormalize` | axes 0 and 1 normalised (`normalize`), axis 1 less its part along axis 0 (`-dot14` in 16 bits, times axis 0 `>> 14`, added in 16 bits), normalised again, axis 2 = `cross14(axis0, axis1)`: after a turn of bombs, missiles, effects, the AI (**read**) |
| `reorthogonalize` | the cheaper correction step: with `d00`, `d11`, `d01` the `dot14`s of axes 0 and 1, `k = ((d01 >> 1) << 14) / ((d11 >> 1) + (d00 >> 1))`, `s0 = 0x8000000 / d00 + 0x2000`, `s1` likewise of `d11`; `axis0 = s0*axis0 - k*axis1`, `axis1 = s1*axis1 - k*axis0` (the old axes, products `>> 14`, 16 bits), axis 2 their cross product |
| `bitLength`, `scaleTo14` | the bits the largest magnitude needs (`bsr + 1`; the magnitudes by `neg`, compared signed, so -2^31 loses to any other component, 0 included); the 32-bit vector shifted to 14 bits (right in 32 bits, or left in 16), returning `bitLength - 14`, 0 for (0, 0, 0) |
| `mulShift17Wide`, `divShift17Wide` | `a * b >> 17` of the 64-bit product, `(a << 17) / b` of a 64-bit dividend (faults as `idiv`) |
| `dotFine`, `crossFine`, `scaleFine`, `addScaledFine`, `add`, `sub`, `sar` | the fine vectors' products, each by `mulShift17Wide`, sums and differences in 32 bits; `crossFine` also with a short second vector (a 1.14 rate turning a fine axis) |
| `fpuLength` | the one length the original takes on the FPU (below) |
| `normalizeFine` | each component `(c << 17) / fpuLength`, x, y, z in turn; a zero vector faults before anything is written |
| `orthonormalizeFine` | as `orthonormalize` with `normalizeFine`, `dotFine`, `addScaledFine`, `crossFine`; a normalisation that faults stops it there |
| `reorthogonalizeFine` | the player's correction step (**read**: from its 128 Hz step): `k = (d01 << 17) / (d00 + d11)`, `s0 = ((d00 + 0x20000) << 17) / (2 * d00)`, `s1` likewise (`divShift17Wide`), the new axes by `scaleFine` as in `reorthogonalize`, axis 2 by `crossFine` |
| `identityPoseFine` | the identity axes and the position 0 |
| `toFine`, `fromFine` | a short vector or axes `<< 3` (sign-extended), and back `>> 3` (arithmetic) cut to 16 bits |
| `positionToFine`, `positionFromFine` | a position `<< 3` (wrapping), and back `>> 3` |

**Faults**: `reorthogonalize` and `reorthogonalizeFine` divide before they write, so a fault (an axis of length 0)
leaves the axes as they were; the layer reports it (`DivisionFault`) as everywhere in `core`.

**The FPU's length** (`fpuLength`, the fine normalisation's): the original loads x, y, z on the x87 FPU, computes
`y*y + z*z`, then `+ x*x`, takes the root, and truncates it to a 64-bit integer (MSVCRT's `_ftol`), of which it keeps
the low 32 bits. Each operation rounds to the precision the program's start-up sets: 53 bits, rounding to nearest
(**read**: its C runtime's start-up sets `_PC_53`; the comparison runs the FPU so). So it is IEEE double arithmetic:
the squares above 2^53 lose bits, and the root of a sum just below a square rounds up to the next integer. `core`
does it in integers (no FPU, no `<cmath>`): each square and sum rounded to 53 bits as a double would round it, the
root rounded down, then one more when the root rounded to 53 bits reaches the next integer `n`, which is when
`(n^2 - sum) * 2^(t-1) <= n - 1`, `2^-t` being half the gap between `n` and the double below it. With the FPU's full
64-bit precision 2.5 % of the lengths near a square would differ (**verified** 2026-12-19, the test's message).

The camera's inverse (`invert`) is used only by the renderer's camera (its prepare), but it is pose math and stands here.

## Tests

- `tests/unit/core/X86Tests.cpp`, everywhere: each operation at the limits (the extremes, the counts 0, 31, 32, 33,
  -1, 255, the faults of every width), and a few `static_assert`s that the layer works at compile time.
- `tests/unit/core/X86CpuTests.cpp`, Windows x64 with MSVC: the same operations run by the CPU itself
  (`X86Cpu.asm`, MASM): the 8 and 16-bit shifts and rotates over every value and the counts 0..63; 32-bit shifts,
  rotates, `shld` and `shrd`, and every division, on values near the limits more often than chance would give them,
  from a fixed random sequence. The faults are caught as the CPU raises them (structured
  exceptions). A deliberate fault in the layer (a count masked to 6 bits, a quotient one too large accepted) fails
  them with hundreds of differences.
- `tests/unit/core/FixedMathTests.cpp`, everywhere: the fixed-point math at its limits, on straight-line tables made by
  the test (so a quirk shows: the arctangent's low byte, the octants, the root's rounding up).
- `tests/unit/fsimcode/FixedMathOriginalTests.cpp`, Windows x86 with MSVC and the game folder (`REBORN_GAME_DIR`):
  the player's `FSIM.LBB` mapped into the test as its loader would (sections, relocations; nothing of it run but the
  routines), each of the original's math routines called through `OriginalCall.asm` with its arguments in
  registers or on the stack, the division faults caught as exceptions, and the result compared with this library's:
  the sine and cosine of every 16-bit angle, the arctangent on a grid of -300..300, the square root of every value
  below 2^22 and around every square, the rest on the edges of 16 and 32 bits and millions of random arguments (about
  30 million calls, 30 s in Release). Without the game the cases pass with a message. A deliberate fault (the
  root's first guess, one octant) fails them with hundreds of thousands of differences.
- `tests/unit/core/RandomTests.cpp`, everywhere: the generators' first steps from known seeds, the draw's ranges (the
  low 16 bits only), the wrap of the state.
- `tests/unit/core/PoseTests.cpp`, everywhere: quarter turns on straight-line tables made by the test (exact),
  vectors and poses through axes, composed and inverted, the sums that wrap, the correction steps and their faults,
  `bitLength`'s -2^31, the fine products, `fpuLength` where the double's rounding decides (values worked out with
  IEEE doubles), the conversions, the camera's inverse (the identity and its slip, axes of 1.25, `k` cut to 16 bits,
  a determinant of 0).
- `tests/unit/fsimcode/RandomPoseOriginalTests.cpp`, Windows x86 with MSVC and the game folder, as above: the
  original's globals (the generators' states) set and read in the mapped image, its member routines called with
  `this` in `ecx` (`OriginalImage::callThis`), its `_ftol` import pointed at MSVCRT's own and the FPU set as the
  game's start-up sets it (53 bits, to nearest). Compared: the simulation's draw and state over 5 sequences of a
  million steps and 2,000 of a thousand (ranges small, at the edges, any), the clouds' generator over 3 of a million
  and 1,000 of a thousand; every turn, short and fine, and the original's placing of an object from its angles (a
  million each, random angles); the products through axes and poses, `cross14`, the transposes, compose,
  `invertRigid`, `bitLength`, `scaleTo14` (a million each, any 16 and 32-bit values and axes of length about 1); the
  two correction steps of both forms (2 million each, axes drifted by a few to a few thousand units, and any); the
  fine products and vector helpers (1 to 2 million each); `fpuLength` against the FPU's own instructions (10
  million, half of them just below a square) and `normalizeFine` against the original's (2 million); the
  conversions (a million each). About 70 million calls, 18 s in Release. Deliberate faults (the root never rounded
  up, the pitch turned the other way, a correction step's divisor, the draw's range mask, a clouds' step) fail them
  with thousands to millions of differences.
- `tests/unit/fsimcode/PipelineOriginalTests.cpp`, the same way: `invert` against the original's camera inverse (3
  million poses, `render-classic.md` "Tests").
- The same portable tests run on Symbian, built with both compilers (`build.md` "Building for Symbian").
- Part of M1's gate (`verification.md` "The gate by stage").
