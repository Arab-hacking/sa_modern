#include <stdlib.h>
#include "PtrList.h"
#include "Pools.h"
// not in Android's, but the original's file works out Camera.h's and handlingMgr.h's constants at startup (84e3e0-84e480,
// #383): their stores start at b745a4, before QuadTree.cpp's ms_pQuadTreeNodePool, and a file's plain globals come
// before its block in .bss, so the block isn't QuadTree.cpp's
#include "Camera.h"
#include "../Vehicles/handlingMgr.h"

// Not PC's, which crashed with a full pool: a node past its room is from the heap. A full pool's New goes through all of
// it, so the pool isn't asked again for the next FULL_POOL_RETRY nodes
#define FULL_POOL_RETRY 10000  // real name unknown

template <typename T, typename P>
static void *NewNode(P &pool, int32 &numUntilRetry)
{
    if (numUntilRetry == 0)
    {
        void *pNode = pool.New();
        if (pNode)
            return pNode;
        numUntilRetry = FULL_POOL_RETRY;
    }
    numUntilRetry--;
    return malloc(sizeof(T));
}

template <typename T, typename P>
static void DeleteNode(P &pool, T *pNode)
{
    if (pool.IsInPool(pNode))
        pool.Delete(pNode);
    else
        free(pNode);
}

void *CPtrNodeSingleLink::operator new(size_t nSize)
{
    static int32 numUntilRetry = 0;
    return NewNode<CPtrNodeSingleLink>(CPools::GetPtrNodeSingleLinkPool(), numUntilRetry);
}

void CPtrNodeSingleLink::operator delete(void *pVoid)
{
    DeleteNode(CPools::GetPtrNodeSingleLinkPool(), (CPtrNodeSingleLink *)pVoid);
}

void *CPtrNodeDoubleLink::operator new(size_t nSize)
{
    static int32 numUntilRetry = 0;
    return NewNode<CPtrNodeDoubleLink>(CPools::GetPtrNodeDoubleLinkPool(), numUntilRetry);
}

void CPtrNodeDoubleLink::operator delete(void *pVoid)
{
    DeleteNode(CPools::GetPtrNodeDoubleLinkPool(), (CPtrNodeDoubleLink *)pVoid);
}

void CPtrListSingleLink::Flush()
{
    CPtrNodeSingleLink *pNode = (CPtrNodeSingleLink *)m_pHead;
    while (pNode)
    {
        CPtrNodeSingleLink *pOldNode = pNode;
        pNode = (CPtrNodeSingleLink *)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

void CPtrListDoubleLink::Flush()
{
    CPtrNodeDoubleLink *pNode = (CPtrNodeDoubleLink *)m_pHead;
    while (pNode)
    {
        CPtrNodeDoubleLink *pOldNode = pNode;
        pNode = (CPtrNodeDoubleLink *)pNode->GetNextPtr();
        pOldNode->Remove(*this);
        delete pOldNode;
    }
}

Int32 CPtrList::CountElements()
{
    Int32 Result = 0;
    CPtrNode *pNode;

    for (pNode = GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
        Result++;
    return Result;
}

bool CPtrList::IsMemberOfList(void *pMember)
{
    CPtrNode *pNode;

    for (pNode = GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
    {
        if (pMember == pNode->GetPtr())
            return true;
    }
    return false;
}
