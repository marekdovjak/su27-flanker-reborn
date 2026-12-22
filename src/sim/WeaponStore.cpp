#include "sim/WeaponStore.h"

#include <new>

namespace reborn::sim
{

namespace
{
template <typename T, size_t kCount>
void resetSlots(WeaponSlots<T, kCount>& slots)
{
    for (size_t i = 0; i < kCount; ++i)
    {
        if (slots.made[i])
        {
            slots.slots[i].~T();
            new (&slots.slots[i]) T();
            slots.made[i] = false;
        }
    }
}
} // namespace

void WeaponStore::reset()
{
    resetSlots(shells);
    resetSlots(dropBodies);
    resetSlots(guidedBodies);
}

} // namespace reborn::sim
