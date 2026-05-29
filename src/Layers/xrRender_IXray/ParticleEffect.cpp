#include "stdafx.h"
 
#include "ParticleEffect.h"
#include <xmmintrin.h> 
#include "HudInitializer.h"

#pragma warning(disable:4996)
#pragma warning(disable:4995)


using namespace PAPI;
using namespace PS;

const u32	PS::uDT_STEP = 33;
const float	PS::fDT_STEP = float(uDT_STEP) / 1000.f;

static void ApplyTexgen(const Fmatrix& mVP)
{
	Fmatrix mTexgen;

	Fmatrix			mTexelAdjust =
	{
		0.5f,				0.0f,				0.0f,			0.0f,
		0.0f,				-0.5f,				0.0f,			0.0f,
		0.0f,				0.0f,				1.0f,			0.0f,
		0.5f,				0.5f,				0.0f,			1.0f
	};

	mTexgen.mul(mTexelAdjust, mVP);
	RCache.set_c("mVPTexgen", mTexgen);
}

void PS::OnEffectParticleBirth(void* owner, u32, PAPI::Particle& m, u32)
{
	CParticleEffect* PE = static_cast<CParticleEffect*>(owner); VERIFY(PE);
	CPEDef* PED = PE->GetDefinition();
	if (PED) {
		if (PED->m_Flags.is(CPEDef::dfRandomFrame))
			m.frame = (u16)iFloor(Random.randI(PED->m_Frame.m_iFrameCount) * 255.f);
		if (PED->m_Flags.is(CPEDef::dfAnimated) && PED->m_Flags.is(CPEDef::dfRandomPlayback) && Random.randI(2))
			m.flags.set(Particle::ANIMATE_CCW, TRUE);
	}
}

void PS::OnEffectParticleDead(void*, u32, PAPI::Particle&, u32)
{
}

//------------------------------------------------------------------------------
// class CParticleEffect
//------------------------------------------------------------------------------
CParticleEffect::CParticleEffect()
{
	m_HandleEffect		= ParticleManager()->CreateEffect(1);		VERIFY(m_HandleEffect >= 0);
	m_HandleActionList	= ParticleManager()->CreateActionList();	VERIFY(m_HandleActionList >= 0);
	m_RT_Flags.zero();
	m_Def = 0;
	m_fElapsedLimit = 0.f;
	m_MemDT = 0;
	m_InitialPosition.set(0, 0, 0);
	m_DestroyCallback = 0;
	m_CollisionCallback = 0;
	m_XFORM.identity();
}

CParticleEffect::~CParticleEffect()
{
 	OnDeviceDestroy();
	ParticleManager()->DestroyEffect(m_HandleEffect);
	ParticleManager()->DestroyActionList(m_HandleActionList);
}

void CParticleEffect::Play()
{
	m_RT_Flags.set(flRT_DefferedStop, FALSE);
	m_RT_Flags.set(flRT_Playing, TRUE);
	ParticleManager()->PlayEffect(m_HandleEffect, m_HandleActionList);
}
void CParticleEffect::Stop(BOOL bDefferedStop)
{
	ParticleManager()->StopEffect(m_HandleEffect, m_HandleActionList, bDefferedStop);
	if (bDefferedStop) {
		m_RT_Flags.set(flRT_DefferedStop, TRUE);
	}
	else {
		m_RT_Flags.set(flRT_Playing, FALSE);
	}
}
void CParticleEffect::RefreshShader()
{
	OnDeviceDestroy();
	OnDeviceCreate();
}

void CParticleEffect::UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM)
{
	m_RT_Flags.set(flRT_XFORM, bXFORM);
	if (bXFORM)				m_XFORM.set(m);
	else {
		m_InitialPosition = m.c;
		ParticleManager()->Transform(m_HandleActionList, m, velocity);
	}
}

void CParticleEffect::OnFrame(u32 frame_dt)
{
	if (!m_Def || !m_RT_Flags.is(flRT_Playing))
	{
		vis.box.set(m_InitialPosition, m_InitialPosition);
		vis.box.grow(EPS_L);
		vis.box.getsphere(vis.sphere.P, vis.sphere.R);
		return;
	}

	if (m_Def && m_RT_Flags.is(flRT_LiveUpdate))
	{
		ParticleManager()->Update(m_HandleEffect, m_HandleActionList, Device.fTimeDelta);
		
		PAPI::Particle* particles = nullptr; u32 p_cnt = 0u;
		ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);

		// our actions
		if (m_Def->m_Flags.is(CPEDef::dfFramed | CPEDef::dfAnimated))
			m_Def->ExecuteAnimate(particles, p_cnt, Device.fTimeDelta);

		if (m_Def->m_Flags.is(CPEDef::dfCollision))
			m_Def->ExecuteCollision(particles, p_cnt, Device.fTimeDelta, this, m_CollisionCallback);

		//-move action
		if (particles && p_cnt != 0u)
		{
			vis.box.invalidate();
			float p_size = 0.f;
			for (u32 i = 0; i < p_cnt; i++)
			{
				Particle& m = particles[i];

				if (!_valid(m.pos))continue;
				vis.box.modify(Fvector(m.pos));
				if (m.size.x > p_size) p_size = m.size.x;
				if (m.size.y > p_size) p_size = m.size.y;
				if (m.size.z > p_size) p_size = m.size.z;
			}
			vis.box.grow(p_size);
			vis.box.getsphere(vis.sphere.P, vis.sphere.R);
		}

		bool deffered_stop = true;
		if (m_Def->m_Flags.is(CPEDef::dfTimeLimit))
		{
			if (!m_RT_Flags.is(flRT_DefferedStop))
			{
				m_fElapsedLimit -= Device.fTimeDelta;
				if (m_fElapsedLimit < 0.f)
				{
					m_fElapsedLimit = m_Def->m_fTimeLimit;
					Stop(true);
					deffered_stop = false;
				}
			}
		}
		if (deffered_stop && m_RT_Flags.is(flRT_DefferedStop) && (0 == p_cnt))
			m_RT_Flags.set(flRT_Playing | flRT_DefferedStop, FALSE);
 
		return;
	}

	if (m_Def && m_RT_Flags.is(flRT_Playing))
	{
		m_MemDT += frame_dt;

		int	StepCount = 0;
		if (m_MemDT >= uDT_STEP)
		{
			// allow maximum of three steps (99ms) to avoid slowdown after loading
			// it will really skip updates at less than 10fps, which is unplayable
			StepCount = m_MemDT / uDT_STEP;
			m_MemDT = m_MemDT % uDT_STEP;
			clamp(StepCount, 0, 3);
		}

		const float dist = RDEVICE.vCameraPosition.distance_to(m_InitialPosition);

		for (; StepCount; StepCount--)
		{
			if (m_Def->m_Flags.is(CPEDef::dfTimeLimit))
			{
				if (!m_RT_Flags.is(flRT_DefferedStop)) {
					m_fElapsedLimit -= fDT_STEP;
					if (m_fElapsedLimit < 0.f) {
						m_fElapsedLimit = m_Def->m_fTimeLimit;
						Stop(true);
						break;
					}
				}
			}

			u32 p_cnt = 0;
			PAPI::Particle* particles = nullptr;

 			{
 				ParticleManager()->Update(m_HandleEffect, m_HandleActionList, fDT_STEP);
 				ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
				// our actions

				if (m_Def->m_Flags.is(CPEDef::dfFramed | CPEDef::dfAnimated))
					m_Def->ExecuteAnimate(particles, p_cnt, fDT_STEP);

				if (m_Def->m_Flags.is(CPEDef::dfCollision))
					m_Def->ExecuteCollision(particles, p_cnt, fDT_STEP, this, m_CollisionCallback);
			}

			//-move action
			if (p_cnt && particles)
			{
				vis.box.invalidate();
				float p_size = 0.f;
				for (u32 i = 0; i < p_cnt; i++)
				{
					Particle& m = particles[i];
					vis.box.modify((Fvector&)m.pos);
					if (m.size.x > p_size)
						p_size = m.size.x;
					if (m.size.y > p_size)
						p_size = m.size.y;
					if (m.size.z > p_size)
						p_size = m.size.z;
				}
				vis.box.grow(p_size);
				vis.box.getsphere(vis.sphere.P, vis.sphere.R);
			}

			if (m_RT_Flags.is(flRT_DefferedStop) && (0 == p_cnt))
			{
				m_RT_Flags.set(flRT_Playing | flRT_DefferedStop, FALSE);
				break;
			}
		}
	}
}

BOOL CParticleEffect::Compile(CPEDef* def)
{
	m_Def = def;
	if (m_Def) {
		// refresh shader
		RefreshShader();

		// append actions
		IReader F(m_Def->m_Actions.pointer(), m_Def->m_Actions.size());
		ParticleManager()->LoadActions(m_HandleActionList, F);
		ParticleManager()->SetMaxParticles(m_HandleEffect, m_Def->m_MaxParticles);
		ParticleManager()->SetCallback(m_HandleEffect, OnEffectParticleBirth, OnEffectParticleDead, this, 0);
		// time limit
		if (m_Def->m_Flags.is(CPEDef::dfTimeLimit))
			m_fElapsedLimit = m_Def->m_fTimeLimit;
	}
	if (def)	shader = def->m_CachedShader;
	return TRUE;
}

void CParticleEffect::SetBirthDeadCB(PAPI::OnBirthParticleCB bc, PAPI::OnDeadParticleCB dc, void* owner, u32 p)
{
	ParticleManager()->SetCallback(m_HandleEffect, bc, dc, owner, p);
}

u32 CParticleEffect::ParticlesCount()
{
	return ParticleManager()->GetParticlesCount(m_HandleEffect);
}

//------------------------------------------------------------------------------
// Render
//------------------------------------------------------------------------------
void CParticleEffect::Copy(dxRender_Visual*)
{
	FATAL("Can't duplicate particle system - NOT IMPLEMENTED");
}

void CParticleEffect::OnDeviceCreate()
{
	if (m_Def) {
		if (m_Def->m_Flags.is(CPEDef::dfSprite)) {
			geom.create(FVF::F_LIT, RCache.Vertex.Buffer(), RCache.QuadIB);
			if (m_Def) shader = m_Def->m_CachedShader;
		}
	}
}

void CParticleEffect::OnDeviceDestroy()
{
	if (m_Def) {
		if (m_Def->m_Flags.is(CPEDef::dfSprite)) {
			geom.destroy();
			shader.destroy();
		}
	}
}

// Fill SPRITE
extern ENGINE_API float		psHUD_FOV;

struct PRS_PARAMS
{
	FVF::LIT* pv;
	u32 particles_cnt;

	PAPI::Particle* particles;
	CParticleEffect* pPE;
};

inline void fsincos(float a, float& s, float& c) { s = sinf(a); c = cosf(a); }

inline void Quad(FVF::LIT*& pv, const Fvector& pos, const Fvector& T, const Fvector& R,
	const Fvector2& lt, const Fvector2& rb, float rx, float ry, u32 clr, float s, float c)
{
	Fvector Vr = Fvector(T).mul(s).add(Fvector(R).mul(c)); Vr.mul(rx);
	Fvector Vt = Fvector(T).mul(c).sub(Fvector(R).mul(s)); Vt.mul(ry);

	pv[0] = { Fvector(pos).sub(Vt).sub(Vr), clr, {lt.x, rb.y} };
	pv[1] = { Fvector(pos).add(Vt).sub(Vr), clr, {lt.x, lt.y} };
	pv[2] = { Fvector(pos).sub(Vt).add(Vr), clr, {rb.x, rb.y} };
	pv[3] = { Fvector(pos).add(Vt).add(Vr), clr, {rb.x, lt.y} };
	pv += 4;
}

void ParticleRenderStream(PRS_PARAMS* prm)
{
 	auto& pe = *prm->pPE;
	
	FVF::LIT* pv = prm->pv;
	float prevAng = FLT_MAX, s = 0, c = 0;
	bool xform = pe.m_RT_Flags.is(CParticleEffect::flRT_XFORM);

	for (u32 i = 0; i < prm->particles_cnt; i++)
	{
		auto& m = prm->particles[i];
		if (prevAng != m.rot.x) { prevAng = m.rot.x; fsincos(prevAng, s, c); }

		Fvector2 lt{ 0,0 }, rb{ 1,1 };
		if (pe.m_Def->m_Flags.is(CPEDef::dfFramed))
			pe.m_Def->m_Frame.CalculateTC(iFloor(float(m.frame) / 255.f), lt, rb);

		float rx = m.size.x * 0.5f, ry = m.size.y * 0.5f;
		float spd = pe.m_Def->m_Flags.is(CPEDef::dfVelocityScale) ? m.vel.magnitude() : 0;
		if (spd > 0) { rx += spd * pe.m_Def->m_VelocityScale.x; ry += spd * pe.m_Def->m_VelocityScale.y; }

		Fvector pos = m.pos; if (xform) pe.m_XFORM.transform_tiny(pos);

		// Выбор ориентации
		Fvector T = RDEVICE.vCameraTop;
		Fvector R = RDEVICE.vCameraRight;
		if (pe.m_Def->m_Flags.is(CPEDef::dfAlignToPath))
		{
			if (spd < EPS_S && pe.m_Def->m_Flags.is(CPEDef::dfWorldAlign))
			{
				Fmatrix M; M.setXYZ(pe.m_Def->m_APDefaultRotation);
				if (xform) M.mulA_43(pe.m_XFORM);
				T = M.k; R = M.i;
			}
			else if (spd >= EPS_S && pe.m_Def->m_Flags.is(CPEDef::dfFaceAlign))
			{
				Fmatrix M; M.identity();
				M.k.div(m.vel, spd);
				M.j.set(0, 1, 0); if (fabsf(M.j.dotproduct(M.k)) > .99f) M.j.set(0, 0, 1);
				M.i.crossproduct(M.j, M.k).normalize();
				M.j.crossproduct(M.k, M.i).normalize();
				if (xform) M.mulA_43(pe.m_XFORM);
				T = M.j; R = M.i;
			}
			else
			{
				Fvector dir = (spd >= EPS_S) ? m.vel / spd :
					Fvector().setHP(-pe.m_Def->m_APDefaultRotation.y, -pe.m_Def->m_APDefaultRotation.x);
				if (xform) pe.m_XFORM.transform_dir(dir);
				R.crossproduct(dir, RDEVICE.vCameraDirection).normalize_safe();
				T = dir;
			}
		}

		Quad(pv, pos, T, R, lt, rb, rx, ry, m.color, s, c);
	}
}

void CParticleEffect::Render(float)
{

 	u32			dwOffset, dwCount;
	// Get a pointer to the particles in gp memory
	PAPI::Particle* particles;
	u32 			p_cnt;
 	ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
	Device.Statistic->Particles_update_Time.Begin();

	if (p_cnt > 0)
	{
		if (m_Def && m_Def->m_Flags.is(CPEDef::dfSprite))
		{
  			FVF::LIT* pv_start = (FVF::LIT*)RCache.Vertex.Lock(p_cnt * 4 * 4, geom->vb_stride, dwOffset);
			FVF::LIT* pv = pv_start;

			// 25% НА пачке из 5000 ефектов всего кушает тоесть 2мс из 8мс
			PRS_PARAMS singleParam;
			singleParam.pv = pv;
			singleParam.particles_cnt = p_cnt;
			singleParam.particles = particles;
			singleParam.pPE = this;
			ParticleRenderStream(&singleParam);

			dwCount = p_cnt << 2;

			RCache.Vertex.Unlock(dwCount, geom->vb_stride);
			if (dwCount)
			{
				hud_transform_helper initalizer(false);
				
				if (GetHudMode())
				{
					RImplementation.rmNear();
 					initalizer.SetHudMode();
					ApplyTexgen(Device.mFullTransform);
				}
			
				RCache.set_xform_world(Fidentity);
				RCache.set_Geometry(geom);
			
				RCache.set_CullMode(m_Def->m_Flags.is(CPEDef::dfCulling) ? (m_Def->m_Flags.is(CPEDef::dfCullCCW) ? CULL_CCW : CULL_CW) : CULL_NONE);
				RCache.Render(D3DPT_TRIANGLELIST, dwOffset, 0, dwCount, 0, dwCount / 2);
				RCache.set_CullMode(CULL_CCW);
			
				if (GetHudMode())
				{
					RImplementation.rmNormal();
					initalizer.SetDefaultMode();
					ApplyTexgen(Device.mFullTransform);
				}
			}
		}
	}
	Device.Statistic->Particles_update_Time.End();

	 
}

