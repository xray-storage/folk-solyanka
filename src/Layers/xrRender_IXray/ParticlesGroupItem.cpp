#include "stdafx.h"
#include "ParticleGroup.h"

#include "../../xrServerEntities/smart_cast.h"
 
#include "PSLibrary.h"
#include "ParticleEffect.h"
using namespace PS;

//------------------------------------------------------------------------------
// Particle Group item
//------------------------------------------------------------------------------
void CParticleGroup::SItem::Set(dxRender_Visual* e)
{
    _effect = e;
}

void CParticleGroup::SItem::Clear()
{
    VisualVec 		visuals;
    GetVisuals(visuals);
    for (VisualVecIt it = visuals.begin(); it != visuals.end(); it++)
    {
        IRenderVisual* pVisual = smart_cast<IRenderVisual*>(*it);
        ::Render->model_Delete_Deffered(pVisual);
        *it = 0;
    }

    //	Igor: zero all pointers! Previous code didn't zero _source_ pointers,
    //	just temporary ones.
    _effect = 0;
    _children_related.clear();
    _children_free.clear();
}

void CParticleGroup::SItem::StartRelatedChild(CParticleEffect* emitter, LPCSTR eff_name, PAPI::Particle& m)
{
    CParticleEffect* C = static_cast<CParticleEffect*>(RImplementation.model_CreatePE(eff_name));
    C->SetHudMode(emitter->GetHudMode());

    Fmatrix M; 				M.identity();
    Fvector vel; 			vel.sub(m.pos, m.posB);
    vel.div(C->m_RT_Flags.is(CParticleEffect::flRT_LiveUpdate) ? Device.fTimeDelta : fDT_STEP);
     
    if (emitter->m_RT_Flags.is(CParticleEffect::flRT_XFORM)) {
        M.set(emitter->m_XFORM);
        M.transform_dir(vel);
    };
    Fvector 				p;
    M.transform_tiny(p, m.pos);
    M.c.set(p);
    C->Play();
    C->UpdateParent(M, vel, FALSE);
    _children_related.push_back(C);
}

void CParticleGroup::SItem::StopRelatedChild(u32 idx)
{
    VERIFY(idx < _children_related.size());
    dxRender_Visual*& V = _children_related[idx];
    ((CParticleEffect*)V)->Stop(TRUE);
    _children_free.push_back(V);
    _children_related[idx] = _children_related.back();
    _children_related.pop_back();
}

void CParticleGroup::SItem::StartFreeChild(CParticleEffect* emitter, LPCSTR nm, PAPI::Particle& m)
{
    CParticleEffect* C = static_cast<CParticleEffect*>(RImplementation.model_CreatePE(nm));
    C->SetHudMode(emitter->GetHudMode());
    if (!C->IsLooped())
    {
        Fmatrix M; 				M.identity();
        Fvector vel; 			vel.sub(m.pos, m.posB);  
        vel.div(C->m_RT_Flags.is(CParticleEffect::flRT_LiveUpdate) ? Device.fTimeDelta : fDT_STEP);

        if (emitter->m_RT_Flags.is(CParticleEffect::flRT_XFORM)) {
            M.set(emitter->m_XFORM);
            M.transform_dir(vel);
        };
        Fvector 				p;
        M.transform_tiny(p, m.pos);
        M.c.set(p);
        C->Play();
        C->UpdateParent(M, vel, FALSE);
        _children_free.push_back(C);
    }
    else
    {
#ifdef _EDITOR        
        Msg("!Can't use looped effect '%s' as 'On Birth' child for group.", nm);
#else
        Debug.fatal(DEBUG_INFO, "Can't use looped effect '%s' as 'On Birth' child for group.", nm);
#endif
    }
}
void CParticleGroup::SItem::Play()
{
    CParticleEffect* E = static_cast<CParticleEffect*>(_effect);
    if (E)
        E->Play();
}
void CParticleGroup::SItem::Stop(BOOL def_stop)
{
    // stop all effects
    CParticleEffect* E = static_cast<CParticleEffect*>(_effect);
    if (E) E->Stop(def_stop);
    VisualVecIt it;
    for (it = _children_related.begin(); it != _children_related.end(); it++)
        static_cast<CParticleEffect*>(*it)->Stop(def_stop);
    for (it = _children_free.begin(); it != _children_free.end(); it++)
        static_cast<CParticleEffect*>(*it)->Stop(def_stop);
   
    // and delete if !deffered
    if (!def_stop)
    {
        for (it = _children_related.begin(); it != _children_related.end(); it++)
        {
             IRenderVisual* pVisual = smart_cast<IRenderVisual*>(*it);
            ::Render->model_Delete_Deffered(pVisual);
            *it = 0;
        }
        for (it = _children_free.begin(); it != _children_free.end(); it++)
        {
             IRenderVisual* pVisual = smart_cast<IRenderVisual*>(*it);
            ::Render->model_Delete_Deffered(pVisual);
            *it = 0;
        }
        _children_related.clear();
        _children_free.clear();
    }
}

BOOL CParticleGroup::SItem::IsPlaying() const
{
    CParticleEffect* E = static_cast<CParticleEffect*>(_effect);
    return E ? E->IsPlaying() : FALSE;
}

void CParticleGroup::SItem::UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM)
{
    CParticleEffect* E = static_cast<CParticleEffect*>(_effect);
    if (E) E->UpdateParent(m, velocity, bXFORM);
}

//------------------------------------------------------------------------------
 
void CParticleGroup::SItem::OnFrame(u32 u_dt, const CPGDef::SEffect& def, Fbox& box, bool& bPlaying)
{
    OPTICK_EVENT("CParticleGroup")
    CParticleEffect* E = smart_cast<CParticleEffect*>(_effect);

    if (E)
    {
        E->OnFrame(u_dt);
        if (E->IsPlaying())
        {
            bPlaying = true;
            if (E->vis.box.is_valid())     box.merge(E->vis.box);
            if (def.m_Flags.is(CPGDef::SEffect::flOnPlayChild) && def.m_OnPlayChildName.size()) {
                PAPI::Particle* particles;
               
                u32 p_cnt;
                PAPI::ParticleManager()->GetParticles(E->GetHandleEffect(), particles, p_cnt);

                VERIFY(p_cnt == _children_related.size());
                if (p_cnt)
                {
                    for (u32 i = 0; i < p_cnt; i++)
                    {
                        PAPI::Particle& m = particles[i];
                        CParticleEffect* C = static_cast<CParticleEffect*>(_children_related[i]);
                        Fmatrix M; 			M.translate(m.pos);
                        Fvector vel; 		
                        vel.sub(m.pos, m.posB);
                        
                        vel.div(C->m_RT_Flags.is(CParticleEffect::flRT_LiveUpdate) ? Device.fTimeDelta : fDT_STEP);
                        C->UpdateParent(M, vel, FALSE);
                    }
                }
            }
        }
    }

    VisualVecIt it;

    if (!_children_related.empty())
    {
        for (it = _children_related.begin(); it != _children_related.end(); it++)
        {
            CParticleEffect* E = smart_cast<CParticleEffect*>(*it);
            if (E)
            {
                E->OnFrame(u_dt);
                if (E->IsPlaying())
                {
                    bPlaying = true;
                    if (E->vis.box.is_valid())     box.merge(E->vis.box);
                }
                else
                {
                    if (def.m_Flags.is(CPGDef::SEffect::flOnPlayChildRewind))
                    {
                        E->Play();
                    }
                }
            }
        }
    }

    if (!_children_free.empty())
    {
        u32 rem_cnt = 0;
        for (it = _children_free.begin(); it != _children_free.end(); it++)
        {
            CParticleEffect* E = smart_cast<CParticleEffect*>(*it);
            if (E)
            {
                E->OnFrame(u_dt);
                if (E->IsPlaying())
                {
                    bPlaying = true;
                    if (E->vis.box.is_valid())
                        box.merge(E->vis.box);
                }
                else
                {
                    rem_cnt++;
                    IRenderVisual* pVisual = smart_cast<IRenderVisual*>(*it);
                    // ::Render->model_Delete(pVisual);
                    ::Render->model_Delete_Deffered(pVisual);
                    *it = 0;
                }
            }
        }

        // remove if stopped
        if (rem_cnt)
        {
            VisualVecIt new_end = std::remove_if(_children_free.begin(), _children_free.end(), [](dxRender_Visual* V) {return V == nullptr; });
            _children_free.erase(new_end, _children_free.end());
        }
    }
}

void CParticleGroup::SItem::OnDeviceCreate()
{
    VisualVec 		visuals;
    GetVisuals(visuals);
    for (VisualVecIt it = visuals.begin(); it != visuals.end(); it++)
        static_cast<CParticleEffect*>(*it)->OnDeviceCreate();
}

void CParticleGroup::SItem::OnDeviceDestroy()
{
    VisualVec 		visuals;
    GetVisuals(visuals);
    for (VisualVecIt it = visuals.begin(); it != visuals.end(); it++)
        static_cast<CParticleEffect*>(*it)->OnDeviceDestroy();
}

u32	CParticleGroup::SItem::ParticlesCount()
{
    u32 p_count = 0;
    VisualVec 		visuals;
    GetVisuals(visuals);
    for (VisualVecIt it = visuals.begin(); it != visuals.end(); it++)
        p_count += static_cast<CParticleEffect*>(*it)->ParticlesCount();
    return p_count;
}

