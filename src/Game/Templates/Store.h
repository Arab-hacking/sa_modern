#pragma once

#include <stddef.h>
#include "../Core/dma.h"

#define STORE_MIN_BLOCK 64  // real name unknown

template <typename T, int SIZE>
class CStore
{
public:
    CStore() { m_nextItem = 0; m_pMoreItems = NULL; }
    void Init() { m_nextItem = 0; }
    // PC's store is m_storeArray alone and had no test for its end: one more item than SIZE was written over what's after
    // it. Here a full store goes on in blocks of SIZE (at least STORE_MIN_BLOCK) items, made as they're needed and kept
    // until the game ends, so an item never moves
    T *GetNextItem() { return &(*this)[m_nextItem++]; }
    T &operator[](int32 i)
    {
        if (i < SIZE)
            return m_storeArray[i];
        i -= SIZE;
        Block **ppBlock = &m_pMoreItems;
        for (;;)
        {
            if (*ppBlock == NULL)
                *ppBlock = new Block;
            if (i < BLOCK_SIZE)
                return (*ppBlock)->m_items[i];
            i -= BLOCK_SIZE;
            ppBlock = &(*ppBlock)->m_pNext;
        }
    }
    int32 GetItemsUsed() { return m_nextItem; }
    void SetItemsUsed(int32 num) { m_nextItem = num; }
    void ForAllItemsUsed(void (T::*func)());
private:
    enum { BLOCK_SIZE = SIZE > STORE_MIN_BLOCK ? SIZE : STORE_MIN_BLOCK };
    struct Block
    {
        Block() { m_pNext = NULL; }
        Block *m_pNext;
        T m_items[BLOCK_SIZE];
    };
    int32 m_nextItem;
    Block *m_pMoreItems;  // not PC's
    T m_storeArray[SIZE];
};

// Defined after the class, where libGTASA's DWARF has it (Store.h:68, declared at :50; every other member's body is in
// the class). cl 13 writes a class template's after-class members out after the in-class ones of every instance, and
// so does the original: ModelInfo.cpp's ten ForAllItemsUsed copies (4c6020-4c61d0) follow all ten stores' constructors,
// Init, GetNextItem and SetItemsUsed. It costs +3 symbol numbers in every reader: inside every count-fragile room but
// PedGroup.cpp's, which the declarations Events.h's queues give back pay for (#3750)
template <typename T, int SIZE>
inline void CStore<T, SIZE>::ForAllItemsUsed(void (T::*func)())
{
    for (int32 i = 0; i < m_nextItem; i++)
        ((*this)[i].*func)();
}
