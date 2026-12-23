// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "AtomicModelInfo.h"
#include "LodAtomicModelInfo.h"

class CTimeInfo
{
protected:
    uint8 m_on;
    uint8 m_off;
    int32 m_otherModel;  // an int16 on PC
public:
    CTimeInfo() { m_otherModel = -1; }
    void SetTimes(uint8 timeOn, uint8 timeOff)
    {
        m_on = timeOn;
        m_off = timeOff;
    }
    int32 GetTimeOn() { return m_on; }
    int32 GetTimeOff() { return m_off; }
    // index: the model's own, not PC's: one of common.bpc's isn't the other of one of the game's
    CTimeInfo *FindOtherTimeModel(const char *pName, int32 index);
    void SetOtherTimeModel(int32 index) { m_otherModel = index; }
    int32 GetOtherTimeModel() { return m_otherModel; }
};

class CTimeModelInfo : public CAtomicModelInfo
{
protected:
    CTimeInfo m_time;
public:
    CTimeModelInfo() {}
    virtual uint8 GetModelType() { return MI_TYPE_TIME; }  // vtable 5
    virtual CTimeInfo *GetTimeInfo() { return &m_time; }  // vtable 6
};

class CLodTimeModelInfo : public CLodAtomicModelInfo
{
protected:
    CTimeInfo m_time;
public:
    CLodTimeModelInfo() {}
    virtual uint8 GetModelType() { return MI_TYPE_TIME; }  // vtable 5
    virtual CTimeInfo *GetTimeInfo() { return &m_time; }  // vtable 6
};
