#include "stdafx.h"

#include "../../xrServerEntities/smart_cast.h"
 
#include "../../xrParticles/psystem.h"
#include "ParticleGroup.h"
#include "PSLibrary.h"
#include "ParticleEffect.h"

using namespace PS;

//------------------------------------------------------------------------------
void OnGroupParticleBirth(void* owner, u32 param, PAPI::Particle& m, u32 idx)
{
    CParticleGroup* PG = static_cast<CParticleGroup*>(owner); 	VERIFY(PG);
    CParticleEffect* PE = static_cast<CParticleEffect*>(PG->items[param]._effect);
    PS::OnEffectParticleBirth(PE, param, m, idx);
    // if have child
    const CPGDef* PGD = PG->GetDefinition();					VERIFY(PGD);
    const CPGDef::SEffect* eff = PGD->m_Effects[param];
    if (eff->m_Flags.is(CPGDef::SEffect::flOnBirthChild))
        PG->items[param].StartFreeChild(PE, *eff->m_OnBirthChildName, m);
    if (eff->m_Flags.is(CPGDef::SEffect::flOnPlayChild))
        PG->items[param].StartRelatedChild(PE, *eff->m_OnPlayChildName, m);
}
void OnGroupParticleDead(void* owner, u32 param, PAPI::Particle& m, u32 idx)
{
    CParticleGroup* PG = static_cast<CParticleGroup*>(owner); VERIFY(PG);
    CParticleEffect* PE = static_cast<CParticleEffect*>(PG->items[param]._effect);
    PS::OnEffectParticleDead(PE, param, m, idx);
    // if have child
    const CPGDef* PGD = PG->GetDefinition();					VERIFY(PGD);
    const CPGDef::SEffect* eff = PGD->m_Effects[param];
    if (eff->m_Flags.is(CPGDef::SEffect::flOnPlayChild))
        PG->items[param].StopRelatedChild(idx);
    if (eff->m_Flags.is(CPGDef::SEffect::flOnDeadChild))
        PG->items[param].StartFreeChild(PE, *eff->m_OnDeadChildName, m);
}

//------------------------------------------------------------------------------
// Particle Group part
//------------------------------------------------------------------------------
CParticleGroup::CParticleGroup()
{
    m_RT_Flags.zero();
    m_InitialPosition.set(0, 0, 0);
}

CParticleGroup::~CParticleGroup()
{
    std::lock_guard lock(onframe_lock);

    for (u32 i = 0; i < items.size(); i++) 
        items[i].Clear();
    items.clear();
}

void CParticleGroup::OnFrame(u32 u_dt)
{
    std::lock_guard lock(onframe_lock);

    if (m_Def && m_RT_Flags.is(flRT_Playing)) 
    {
        float ct = m_CurrentTime;
        float f_dt = float(u_dt) / 1000.f;

        int IndexItem = 0;
        for (auto& Effect : m_Def->m_Effects)
        {
            if (Effect->m_Flags.is(CPGDef::SEffect::flEnabled)) 
            {             
                SItem& I = items[IndexItem];
                if (I.IsPlaying()) 
                {
                    if ((ct <= Effect->m_Time1) && (ct + f_dt >= Effect->m_Time1))
                        I.Stop(Effect->m_Flags.is(CPGDef::SEffect::flDefferedStop));
                }
                else 
                {
                     if (!m_RT_Flags.is(flRT_DefferedStop) && (ct <= Effect->m_Time0) && (ct + f_dt >= Effect->m_Time0))
                        I.Play();
                }
            }
             IndexItem++;
        }
        m_CurrentTime += f_dt;
        if ((m_CurrentTime > m_Def->m_fTimeLimit) && (m_Def->m_fTimeLimit > 0.f))
            if (!m_RT_Flags.is(flRT_DefferedStop)) Stop(true);

        bool bPlaying = false;
        Fbox box; box.invalidate();
        IndexItem = 0;
        for (auto& ITEM : items)
        {
            ITEM.OnFrame(u_dt, *m_Def->m_Effects[IndexItem], box, bPlaying);
            IndexItem++;
        }
        if (m_RT_Flags.is(flRT_DefferedStop) && !bPlaying) {
            m_RT_Flags.set(flRT_Playing | flRT_DefferedStop, FALSE);
        }
        if (box.is_valid()) {
            vis.box.set(box);
            vis.box.getsphere(vis.sphere.P, vis.sphere.R);
        }
    }
    else 
    {
        vis.box.set(m_InitialPosition, m_InitialPosition);
        vis.box.grow(EPS_L);
        vis.box.getsphere(vis.sphere.P, vis.sphere.R);
    }
}

void CParticleGroup::UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM)
{
    m_InitialPosition = m.c;
    std::lock_guard lock(onframe_lock);
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); i_it++)
        i_it->UpdateParent(m, velocity, bXFORM);
}

BOOL CParticleGroup::Compile(CPGDef* def)
{
    m_Def = def;
    std::lock_guard lock(onframe_lock);
    // destroy existing
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); i_it++)
        i_it->Clear();
    items.clear();
    // create new
    if (m_Def) {
        items.resize(m_Def->m_Effects.size());
        for (CPGDef::EffectVec::const_iterator e_it = m_Def->m_Effects.begin(); e_it != m_Def->m_Effects.end(); e_it++) {
            CParticleEffect* eff = (CParticleEffect*)RImplementation.model_CreatePE(*(*e_it)->m_EffectName);
            eff->SetBirthDeadCB(OnGroupParticleBirth, OnGroupParticleDead, this, u32(e_it - m_Def->m_Effects.begin()));
            items[e_it - def->m_Effects.begin()].Set(eff);
        }
    }
    return TRUE;
}

void CParticleGroup::Play()
{
    m_CurrentTime = 0;
    m_RT_Flags.set(flRT_DefferedStop, FALSE);
    m_RT_Flags.set(flRT_Playing, TRUE);
}

void CParticleGroup::Stop(BOOL bDefferedStop)
{
    if (bDefferedStop) {
        m_RT_Flags.set(flRT_DefferedStop, TRUE);
    }
    else {
        m_RT_Flags.set(flRT_Playing, FALSE);
    }
    std::lock_guard lock(onframe_lock);
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); i_it++) i_it->Stop(bDefferedStop);
}

void CParticleGroup::OnDeviceCreate()
{
    std::lock_guard lock(onframe_lock);
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); i_it++)
        i_it->OnDeviceCreate();
}

void CParticleGroup::OnDeviceDestroy()
{
    std::lock_guard lock(onframe_lock);
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); i_it++) 
        i_it->OnDeviceDestroy();
}

u32 CParticleGroup::ParticlesCount()
{
    std::lock_guard lock(onframe_lock);
    int p_count = 0;
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); i_it++)
        p_count += i_it->ParticlesCount();
    return p_count;
}

void CParticleGroup::SetHudMode(bool b)
{
    std::lock_guard lock(onframe_lock);
    for (SItemVecIt i_it = items.begin(); i_it != items.end(); ++i_it)
    {
        CParticleEffect* E = static_cast<CParticleEffect*>(i_it->_effect);
        E->SetHudMode(b);
    }
}

bool CParticleGroup::GetHudMode()
{
    std::lock_guard lock(onframe_lock);
    if (items.size())
    {
        CParticleEffect* E = static_cast<CParticleEffect*>(items[0]._effect);
        return E->GetHudMode();
    }
    else
        return FALSE;
}



void		CParticleGroup::SetFirePoint(bool b)
{
    std::lock_guard lock(onframe_lock);

    for (SItemVecIt i_it = items.begin(); i_it != items.end(); ++i_it)
    {
        CParticleEffect* E = static_cast<CParticleEffect*>(i_it->_effect);
        E->SetFirePoint(b);
    }
}

bool		CParticleGroup::GetFirePoint()
{
    std::lock_guard lock(onframe_lock);
    if (items.size())
    {
        CParticleEffect* E = static_cast<CParticleEffect*>(items[0]._effect);
        return E->GetFirePoint();
    }
    else
        return FALSE;
}
