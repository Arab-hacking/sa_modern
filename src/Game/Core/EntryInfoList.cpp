#include <stdlib.h>
#include "EntryInfoNode.h"
#include "EntryInfoList.h"
#include "Pools.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84dc30-84dcd0, #383)
#include "Camera.h"
#include "../Vehicles/handlingMgr.h"

void *CEntryInfoNode::operator new(size_t nSize)
{
    // not PC's, which crashed with a full pool: a node past its room is from the heap (as PtrList.cpp's)
    void *pNode = CPools::GetEntryInfoNodePool().New();
    return pNode ? pNode : malloc(sizeof(CEntryInfoNode));
}

void CEntryInfoNode::operator delete(void *pVoid)
{
    CEntryInfoNode *pNode = (CEntryInfoNode *)pVoid;
    if (CPools::GetEntryInfoNodePool().IsInPool(pNode))
        CPools::GetEntryInfoNodePool().Delete(pNode);
    else
        free(pNode);
}

void CEntryInfoList::Flush()
{
    CEntryInfoNode *pNode = m_pHead;
    while (pNode)
    {
        CEntryInfoNode *pOldNode = pNode;
        pNode = pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}
