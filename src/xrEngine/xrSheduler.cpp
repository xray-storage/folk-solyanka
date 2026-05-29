#include "stdafx.h"
#include "xrSheduler.h"
#include "IGame_Persistent.h"

xrCriticalSection csScheduler;

//-------------------------------------------------------------------------------------

void CSheduler::Initialize()
{
    m_current_step_obj = nullptr;
    m_processing_now = false;
    mUpdateTimeLast = 0;
}

void CSheduler::Destroy()
{
    std::lock_guard<xrCriticalSection> lock(csScheduler);

    for (int i = 0; i < 16; i++)
        Items[i].clear();

    mUpdateTimeLast = 0;
    m_update_alife = nullptr;
}

//-------------------------------------------------------------------------------------

void CSheduler::Push(Item& I)
{
    std::lock_guard<xrCriticalSection> lock(csScheduler);
    Items[I.Object->shedule.e_object_type].push_back(I);
}

//-------------------------------------------------------------------------------------
// Register / Unregister

void CSheduler::Register(ISheduled* A, TypeShedule type)
{
    if (!A) return;

    A->shedule.e_object_type = type;

    Item TNext;
    TNext.dwTimeForExecute = Device.dwTimeGlobal;
    TNext.dwTimeOfLastExecute = Device.dwTimeGlobal;
    TNext.Object = A;
    TNext.scheduled_name = A->shedule_Name();
    TNext.Destroy = false;

    Push(TNext);
}

void CSheduler::Unregister(ISheduled* A)
{
    if (!A) return;

    std::lock_guard<xrCriticalSection> lock(csScheduler);

    auto& vec = Items[A->shedule.e_object_type];

    for (auto& item : vec)
    {
        if (item.Object == A)
        {
            item.Destroy = true;
        }
    }
}

void CSheduler::Cleanup()
{
    std::lock_guard<xrCriticalSection> lock(csScheduler);

    for (auto& vec : Items)
    {
        xr_vector<Item> filtered;
        filtered.reserve(vec.size());

        for (auto& item : vec)
        {
            if (!item.Destroy && item.Object)
                filtered.push_back(item);
        }

        vec.swap(filtered);
    }
}

//-------------------------------------------------------------------------------------
void CSheduler::ProcessRealTime()
{
    std::lock_guard<xrCriticalSection> lock(csScheduler);

    u32 dwTime = Device.dwTimeGlobal;

    for (auto& T : Items[eTypeRT])
    {
        if (!T.Object || T.Destroy || T.Object->shedule.destroy_relcase)
            continue;

        u32 Elapsed = dwTime - T.dwTimeOfLastExecute;

        T.Object->shedule_Update(Elapsed);
        T.dwTimeOfLastExecute = dwTime;
    }

    for (auto& T : Items[eTypeAlways])
    {
        if (!T.Object || T.Destroy || T.Object->shedule.destroy_relcase)
            continue;

        u32 Elapsed = dwTime - T.dwTimeOfLastExecute;

        T.Object->shedule_Update(Elapsed);
        T.dwTimeOfLastExecute = dwTime;
    }
}

void CSheduler::ProcessStep(xr_vector<Item>& VEC, TaskFunction Funct, bool use_skip)
{
    u32 dwTime = Device.dwTimeGlobal;

    xr_vector<Item> next_frame;
    next_frame.reserve(VEC.size());

    CTimer timer;
    timer.Start();

    std::lock_guard<xrCriticalSection> lock(csScheduler);

    size_t processed_count = 0;

    for (size_t i = 0; i < VEC.size(); ++i)
    {
        Item& T = VEC[i];

        if (T.Destroy || !T.Object || !T.Object->shedule_Needed())
            continue;

        // ещё не время
        if (T.dwTimeForExecute >= dwTime)
        {
            next_frame.push_back(T);
            continue;
        }

        m_current_step_obj = T.Object;

        u32 Elapsed = dwTime - T.dwTimeOfLastExecute;

        u32 dwMin = _max(u32(30), T.Object->shedule.t_min);
        u32 dwMax = (1000 + T.Object->shedule.t_max) / 2;
        float scale = T.Object->shedule_Scale();

        u32 dwUpdate = ((dwMin + iFloor(float(dwMax - dwMin))) * scale);
        clamp(dwUpdate, u32(10), u32(1000));

        float dwElapsed = clampr(
            Elapsed,
            u32(1),
            u32(_max(u32(T.Object->shedule.t_max), u32(1000)))
        );

        if (Funct == eTypeMT)
            T.Object->shedule_update_mt(dwElapsed);
        else
            T.Object->shedule_Update(dwElapsed);

        // объект мог удалиться во время update
        if (!m_current_step_obj)
            continue;

        Item next;
        next.dwTimeForExecute = dwTime + iFloor(dwUpdate * Random.randF(0.9f, 1.25f));
        next.dwTimeOfLastExecute = dwTime;
        next.Object = m_current_step_obj;
        next.scheduled_name = m_current_step_obj->shedule_Name();
        next.dwElapsed = dwElapsed;
        next.Destroy = false;

        next_frame.push_back(next);

        processed_count++;

        // ограничение по времени (skip)
        if (use_skip && timer.GetElapsed_ms() > 5)
        {
            // добавляем остаток без изменений
            for (size_t j = i + 1; j < VEC.size(); ++j)
            {
                if (!VEC[j].Destroy && VEC[j].Object)
                    next_frame.push_back(VEC[j]);
            }
            break;
        }
    }

    VEC.swap(next_frame);
}

//-------------------------------------------------------------------------------------
void CSheduler::Update()
{
    OPTICK_EVENT("CSheduler::Update");

    m_processing_now = true;

    ProcessRealTime();

    if (mUpdateTimeLast < Device.dwTimeGlobal && g_dedicated_server)
    {
        mUpdateTimeLast = Device.dwTimeGlobal + 1000;

        if (m_update_alife)
            m_update_alife();
    }
    else
    {
        ProcessStep(Items[eTypeLua], eTypeOriginal, false);
        ProcessStep(Items[eTypeZones], eTypeMT, true);
    }

    m_processing_now = false;

    Cleanup();
}