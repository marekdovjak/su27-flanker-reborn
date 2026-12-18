; Calls a routine of the original's code mapped by OriginalImage (Windows x86, MASM): registers in, eax out.
; The routines keep the registers they do not return in, or the caller does not need them.
.686
.model flat, C
.code

; uint32_t rebornCallRegisters(const void* routine, uint32_t eaxIn, uint32_t edxIn, uint32_t ebxIn, uint32_t ecxIn)
rebornCallRegisters proc
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    mov eax, [ebp + 12]
    mov edx, [ebp + 16]
    mov ebx, [ebp + 20]
    mov ecx, [ebp + 24]
    call dword ptr [ebp + 8]
    lea esp, [ebp - 12]
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret
rebornCallRegisters endp

; uint32_t rebornCallStack(const void* routine, const uint32_t* args, uint32_t count): the arguments pushed from the
; last to the first, the caller removes them (the original's routines return with a plain ret).
rebornCallStack proc
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    mov ecx, [ebp + 16]
    mov esi, [ebp + 12]
next:
    test ecx, ecx
    jz call_it
    push dword ptr [esi + ecx * 4 - 4]
    dec ecx
    jmp next
call_it:
    call dword ptr [ebp + 8]
    lea esp, [ebp - 12]
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret
rebornCallStack endp

end
