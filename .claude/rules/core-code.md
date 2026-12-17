---
paths:
  - "src/core/**"
  - "src/data/**"
  - "src/sim/**"
  - "src/scene/**"
  - "src/audio/**"
  - "src/render/**"
---

# The portable core: rules for its code

These libraries build for every platform, Symbian included (GCC 14.2 with an uncertain C++ library). Details and
reasons: `.claude/docs/architecture.md` "The language and the rules of the code".

- C++20; no exceptions, no RTTI, no iostreams; standard headers only from the allow list in `architecture.md`; small
  containers of our own. A new standard header goes into the list first, with why.
- Anything of the original in fixed-width types (`int32_t`, `uint16_t`); never `long` (64-bit on macOS).
- The original's arithmetic goes through the x86 layer of `core` (wrapping, shifts, 64-bit products, faulting
  division). Never rely on signed overflow, on `long double`, or on the compiler contracting `a * b + c`.
- File structs: packed, `static_assert` on the size and every offset, read with `memcpy`, never a pointer to a
  packed member.
- **The simulation stays faithful.** A change in `sim`, `core`'s math or `data`'s converters can change a track's
  state: run the track gate (`verification.md`) before it lands. A deliberate deviation from the original only
  behind an option, off by default, recorded in a track's head, and decided in `decisions.md`.
