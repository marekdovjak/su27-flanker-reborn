; The x86 instructions the integer layer of core stands for (src/core/X86.h), run by the CPU itself: the reference
; of tests/unit/core/X86CpuTests.cpp on Windows x64 (MSVC, MASM). In 64-bit mode these instructions on 8, 16 and
; 32-bit registers behave as in the original's 32-bit code.
; The Windows x64 calling convention: arguments in rcx, rdx, r8, r9; the result in rax.

.code

; uint32_t cpu<op><bits>(uint32_t value, uint32_t count): the register's bits zero-extended into eax.
SHIFT_OP MACRO name, op, reg, extend
name PROC
    mov eax, ecx
    mov ecx, edx
    op reg, cl
    extend
    ret
name ENDP
ENDM

SHIFT_OP cpuShl8,  shl, al,  <movzx eax, al>
SHIFT_OP cpuShr8,  shr, al,  <movzx eax, al>
SHIFT_OP cpuSar8,  sar, al,  <movzx eax, al>
SHIFT_OP cpuRol8,  rol, al,  <movzx eax, al>
SHIFT_OP cpuRor8,  ror, al,  <movzx eax, al>
SHIFT_OP cpuShl16, shl, ax,  <movzx eax, ax>
SHIFT_OP cpuShr16, shr, ax,  <movzx eax, ax>
SHIFT_OP cpuSar16, sar, ax,  <movzx eax, ax>
SHIFT_OP cpuRol16, rol, ax,  <movzx eax, ax>
SHIFT_OP cpuRor16, ror, ax,  <movzx eax, ax>
SHIFT_OP cpuShl32, shl, eax, <>
SHIFT_OP cpuShr32, shr, eax, <>
SHIFT_OP cpuSar32, sar, eax, <>
SHIFT_OP cpuRol32, rol, eax, <>
SHIFT_OP cpuRor32, ror, eax, <>

; uint32_t cpuShld(uint32_t dest, uint32_t source, uint32_t count)
cpuShld PROC
    mov eax, ecx
    mov ecx, r8d
    shld eax, edx, cl
    ret
cpuShld ENDP

; uint32_t cpuShrd(uint32_t dest, uint32_t source, uint32_t count)
cpuShrd PROC
    mov eax, ecx
    mov ecx, r8d
    shrd eax, edx, cl
    ret
cpuShrd ENDP

; int32_t cpuIdiv32(int64_t dividend, int32_t divisor, int32_t* remainder): edx:eax / divisor.
cpuIdiv32 PROC
    mov r10d, edx
    mov rax, rcx
    mov rdx, rcx
    shr rdx, 32
    idiv r10d
    mov dword ptr [r8], edx
    ret
cpuIdiv32 ENDP

; uint32_t cpuDiv32(uint64_t dividend, uint32_t divisor, uint32_t* remainder)
cpuDiv32 PROC
    mov r10d, edx
    mov rax, rcx
    mov rdx, rcx
    shr rdx, 32
    div r10d
    mov dword ptr [r8], edx
    ret
cpuDiv32 ENDP

; int32_t cpuIdiv16(int32_t dividend, int32_t divisor, int32_t* remainder): dx:ax / divisor's low 16 bits.
cpuIdiv16 PROC
    mov r10d, edx
    mov eax, ecx
    mov edx, ecx
    shr edx, 16
    idiv r10w
    movsx edx, dx
    mov dword ptr [r8], edx
    movsx eax, ax
    ret
cpuIdiv16 ENDP

; uint32_t cpuDiv16(uint32_t dividend, uint32_t divisor, uint32_t* remainder)
cpuDiv16 PROC
    mov r10d, edx
    mov eax, ecx
    mov edx, ecx
    shr edx, 16
    div r10w
    movzx edx, dx
    mov dword ptr [r8], edx
    movzx eax, ax
    ret
cpuDiv16 ENDP

; int32_t cpuIdiv8(int32_t dividend, int32_t divisor, int32_t* remainder): ax / divisor's low 8 bits.
cpuIdiv8 PROC
    mov r10d, edx
    mov eax, ecx
    idiv r10b
    movsx edx, ah
    mov dword ptr [r8], edx
    movsx eax, al
    ret
cpuIdiv8 ENDP

; uint32_t cpuDiv8(uint32_t dividend, uint32_t divisor, uint32_t* remainder)
cpuDiv8 PROC
    mov r10d, edx
    mov eax, ecx
    div r10b
    movzx edx, ah
    mov dword ptr [r8], edx
    movzx eax, al
    ret
cpuDiv8 ENDP

END
