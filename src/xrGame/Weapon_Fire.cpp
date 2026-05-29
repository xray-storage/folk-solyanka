// WeaponFire.cpp: implementation of the CWeapon class.
// function responsible for firing with CWeapon
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "Weapon.h"
#include "ParticlesObject.h"
#include "entity.h"
#include "actor.h"

#include "actoreffector.h"
#include "effectorshot.h"

#include "level_bullet_manager.h"

#include "game_cl_mp.h"

#define FLAME_TIME 0.05f


float _nrand(float sigma)
{
#define ONE_OVER_SIGMA_EXP (1.0f / 0.7975f)

	if (sigma == 0) return 0;

	float y;
	do {
		y = -logf(Random.randF());
	} while (Random.randF() > expf(-_sqr(y - 1.0f) * 0.5f));
	if (rand() & 0x1)	return y * sigma * ONE_OVER_SIGMA_EXP;
	else				return -y * sigma * ONE_OVER_SIGMA_EXP;
}

void random_dir(Fvector& tgt_dir, const Fvector& src_dir, float dispersion)
{
	float sigma = dispersion / 3.f;
	float alpha = clampr(_nrand(sigma), -dispersion, dispersion);
	float theta = Random.randF(0, PI);
	float r = tan(alpha);
	Fvector 			U, V, T;
	Fvector::generate_orthonormal_basis(src_dir, U, V);
	U.mul(r * _sin(theta));
	V.mul(r * _cos(theta));
	T.add(U, V);
	tgt_dir.add(src_dir, T).normalize();
}

float CWeapon::GetWeaponDeterioration()
{
	return conditionDecreasePerShot;
};

void CWeapon::FireTrace(const Fvector& P, const Fvector& D)
{
	VERIFY(m_magazine.size());

	CCartridge& l_cartridge = m_magazine.back();
 	VERIFY(u16(-1) != l_cartridge.bullet_material_idx);
	//-------------------------------------------------------------	
	bool is_tracer = m_bHasTracers && !!l_cartridge.m_flags.test(CCartridge::cfTracer);
	if (is_tracer && !IsGameTypeSingle())
		is_tracer = is_tracer	/*&& (m_magazine.size() % 3 == 0)*/ && !IsSilencerAttached();

	l_cartridge.m_flags.set(CCartridge::cfTracer, is_tracer);
	if (m_u8TracerColorID != u8(-1))
		l_cartridge.param_s.u8ColorID = m_u8TracerColorID;
	//-------------------------------------------------------------
	//повысить изношенность оружия с учетом влияния конкретного патрона
	ChangeCondition(-GetWeaponDeterioration() * l_cartridge.param_s.impair);

	float fire_disp = 0.f;

	if (fsimilar(fire_disp, 0.f))
	{
		fire_disp = GetFireDispersion(true);
	}


	bool SendHit = SendHitAllowed(H_Parent());
	//выстерлить пулю (с учетом возможной стрельбы дробью)
	for (int i = 0; i < l_cartridge.param_s.buckShot; ++i)
	{
		FireBullet(P, D, fire_disp, l_cartridge, H_Parent()->ID(), ID(), SendHit);
	}

	StartShotParticles();

	if (m_bLightShotEnabled)
		Light_Start();

	// Ammo
	try
	{
		m_magazine.pop_back();
	}
	catch (...)
	{
		Msg("Magazine: %u", m_magazine.size());
	}

	--iAmmoElapsed;

	VERIFY((u32)iAmmoElapsed == m_magazine.size());
}

void CWeapon::StopShooting()
{
	//принудительно останавливать зацикленные партиклы
	SwitchState(eIdle);
 	bWorking = false;
}  

void CWeapon::FireStart()
{
	CShootingObject::FireStart();
}

void CWeapon::FireEnd()
{
	CShootingObject::FireEnd();
	StopShotEffector();
}