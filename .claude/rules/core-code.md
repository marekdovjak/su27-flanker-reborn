---
paths:
  - "src/core/**"
  - "src/data/**"
  - "src/sim/**"
  - "src/scene/**"
  - "src/audio/**"
  - "src/net/**"
  - "src/ui/**"
  - "src/menu/**"
  - "src/editor/**"
  - "src/render/classic/**"
  - "src/render/modern/**"
  - "src/render/gl/**"
  - "src/render/ui/**"
  - "src/render/touch/**"
---

# The portable core: rules for its code

These libraries build for every platform, Symbian included (with both of its compilers, decided by M0). Details
and reasons: `.claude/docs/architecture.md` "The language and the rules of the code".

- C++20 (decided by M0, `decisions.md`); no exceptions, no RTTI, no iostreams; no `<cstring>`, no `<cmath>`;
  standard headers only from the allow list in `architecture.md`; small containers of our own. A new standard header
  goes into the list first, with why.
- Anything of the original in fixed-width types (`int32_t`, `uint16_t`); never `long` (64-bit on macOS).
- The original's arithmetic goes through the x86 layer of `core` (wrapping, shifts, 64-bit products, faulting
  division). Never rely on signed overflow, on `long double`, or on the compiler contracting `a * b + c`.
- An array of a few hundred structs or more is declared without `{}` (`std::array<T, N> x;`), every member of `T` with
  its own initialiser: with the `{}` MSVC takes gigabytes for each file that includes it (`build.md` "Traps").
- File structs: packed twice (`#pragma pack(push, 1)` and `struct REBORN_PACKED Name`, so GCC and Clang refuse a
  pointer to a member), `static_assert` on the size and every offset, read with `memcpy`, never a pointer to a
  packed member.
- **The simulation stays faithful.** A change in `sim`, `core`'s math or `data`'s converters can change a flight's
  state: run the gate of the current stage (`verification.md` "The gate by stage") before it lands; what once passed
  stays in the gate. A deliberate deviation from the original only
  behind an option, recorded in a track's head, decided in `decisions.md`, and off wherever a flight is compared or
  shared with the original (the corrections: on for a player's flights from the menu since 2026-12-31).
