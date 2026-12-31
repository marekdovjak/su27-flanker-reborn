// Compiler B alone: the player's `new` and `delete` in the heap of the thread they are called in, as compiler A's are.
// The runtime's own (mimalloc) gives 16 MB in all and no large block, less than the modern renderer takes behind the
// menu (.claude/docs/build.md "Traps", player.md "The live background"). The linker's --wrap (CMakeLists.txt) sends
// every call of them here. What is made in a thread is deleted there.
#include <cstddef>

// PlayerSymbian.cpp
extern "C" void* reborn_player_allocate(unsigned size);
extern "C" void reborn_player_free(void* block);

#define REBORN_WRAPPED(symbol) __asm__("__wrap_" symbol)
void* wrappedNew(std::size_t size) REBORN_WRAPPED("_Znwj");
void* wrappedNewArray(std::size_t size) REBORN_WRAPPED("_Znaj");
void* wrappedNewOrNull(std::size_t size, const void*) REBORN_WRAPPED("_ZnwjRKSt9nothrow_t");
void* wrappedNewArrayOrNull(std::size_t size, const void*) REBORN_WRAPPED("_ZnajRKSt9nothrow_t");
void wrappedDelete(void* block) REBORN_WRAPPED("_ZdlPv");
void wrappedDeleteArray(void* block) REBORN_WRAPPED("_ZdaPv");
void wrappedDeleteSized(void* block, std::size_t) REBORN_WRAPPED("_ZdlPvj");
void wrappedDeleteArraySized(void* block, std::size_t) REBORN_WRAPPED("_ZdaPvj");
void wrappedDeleteOrNull(void* block, const void*) REBORN_WRAPPED("_ZdlPvRKSt9nothrow_t");
void wrappedDeleteArrayOrNull(void* block, const void*) REBORN_WRAPPED("_ZdaPvRKSt9nothrow_t");

void* wrappedNew(std::size_t size)
{
    return reborn_player_allocate(static_cast<unsigned>(size));
}

void* wrappedNewArray(std::size_t size)
{
    return reborn_player_allocate(static_cast<unsigned>(size));
}

void* wrappedNewOrNull(std::size_t size, const void*)
{
    return reborn_player_allocate(static_cast<unsigned>(size));
}

void* wrappedNewArrayOrNull(std::size_t size, const void*)
{
    return reborn_player_allocate(static_cast<unsigned>(size));
}

void wrappedDelete(void* block)
{
    reborn_player_free(block);
}

void wrappedDeleteArray(void* block)
{
    reborn_player_free(block);
}

void wrappedDeleteSized(void* block, std::size_t)
{
    reborn_player_free(block);
}

void wrappedDeleteArraySized(void* block, std::size_t)
{
    reborn_player_free(block);
}

void wrappedDeleteOrNull(void* block, const void*)
{
    reborn_player_free(block);
}

void wrappedDeleteArrayOrNull(void* block, const void*)
{
    reborn_player_free(block);
}
