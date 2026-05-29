#include "StdAfx.h"
#include "base_monster_net_state.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "sound_player.h"
#include "ai/monsters/control_animation_base.h"
 
void CBaseMonster_Net_State::fill_state()
{
	SPHNetState state;
	CPHSynchronize* pPhSync = Monster->PHGetSyncItem(0); if (pPhSync) pPhSync->get_State(state);
	CControl_Com* pCapturer = Monster->control().get_capturer(ControlCom::eControlAnimation);

	// physics flag
	NET_STATE.HasPhysicSync = !!pPhSync;
	NET_STATE.HasAnimNoLoop = pCapturer && pCapturer->ced() != NULL;
	NET_STATE.HasCustomFlag = Monster->HasCustomSyncFlag();
	NET_STATE.HasSoundToPlay = Monster->m_sv_snd_sync_flag == snd_flags::monster_sound_play;
	NET_STATE.HasSoundToPlayDelay = Monster->m_sv_snd_sync_flag == snd_flags::monster_sound_play_with_delay;

	NET_STATE.health = Monster->GetfHealth();
	NET_STATE.physic_enabled = NET_STATE.HasPhysicSync ? state.enabled : false;
	NET_STATE.physic_position = NET_STATE.HasPhysicSync ? state.position : Monster->Position();

	NET_STATE.fv_direction.yaw		= Monster->movement().m_body.current.yaw;
	NET_STATE.fv_direction.pitch	= Monster->movement().m_body.current.pitch;

	if (NET_STATE.HasCustomFlag)
		NET_STATE.custom_flag = Monster->GetCustomSyncFlag();

	NET_STATE.SoundType = Monster->m_sv_snd_sync_sound;
	NET_STATE.sound_delay = u16(Monster->m_sv_snd_sync_sound_delay / 1000);

	if (NET_STATE.HasAnimNoLoop)
	{
		SControlAnimationData* ctrl_anim = (SControlAnimationData*)Monster->control().data(pCapturer, ControlCom::eControlAnimation);
		NET_STATE.u_motion_idx = ctrl_anim->global.get_motion().idx;
	}
	else
	{
		IKinematicsAnimated* ik_anim_obj = smart_cast<IKinematicsAnimated*>(Monster->Visual());
		NET_STATE.u_motion_idx = ik_anim_obj->ID_Cycle_Safe(Monster->m_anim_base->cur_anim_info().name).idx;
	}

	// reset sounds
	Monster->m_sv_snd_sync_flag = snd_flags::monster_sound_no;
	Monster->m_sv_snd_sync_sound = 0;
	Monster->m_sv_snd_sync_sound_delay = 0;
}

void CBaseMonster_Net_State::get_state()
{
	if (NET_STATE.HasCustomFlag)
		Monster->ProcessCustomSyncFlag_CL(NET_STATE.custom_flag);

	// set health
	Monster->SetfHealth(NET_STATE.health);

	// apply physics and position
	if (NET_STATE.HasPhysicSync && !Monster->m_bSkipCorrectionPrediction)
	{
		monster_interpolation::net_update_A N_A;
		N_A.State.enabled = NET_STATE.physic_enabled;
		N_A.State.linear_vel = { 0,0,0 };
		N_A.State.position = NET_STATE.physic_position;
		N_A.o_torso = NET_STATE.fv_direction;
		N_A.dwTimeStamp = NET_STATE.dwPhysicTime;

		// interpocation
		Monster->postprocess_packet(N_A);
	}
	else
	{
		Fmatrix M;
		M.setHPB(0.0f, -NET_STATE.fv_direction.pitch, 0.0f);
		Monster->XFORM().mulB_43(M);
		Monster->XFORM().rotateY(NET_STATE.fv_direction.yaw);

		// pavel: should be after rotation
		Monster->XFORM().translate_over(NET_STATE.physic_position);
		Monster->Position().set(NET_STATE.physic_position); // we need it?

		// pavel: not tested. We need it?
		if (!Monster->g_Alive())
		{
			Monster->PHUnFreeze();
		}
		Monster->NET_A.clear();
		Monster->m_bSkipCorrectionPrediction = false;
	}

	// Ситуация когда далеко от игрока
	Fvector POS = NET_STATE.physic_position;
	float D = POS.distance_to(Monster->Position());
	if (D > 30.0f)
	{
		Fmatrix M;
		M.setHPB(0.0f, -NET_STATE.fv_direction.pitch, 0.0f);
		Monster->XFORM().mulB_43(M);
		Monster->XFORM().rotateY(NET_STATE.fv_direction.yaw);

		// pavel: should be after rotation
		Monster->XFORM().translate_over(NET_STATE.physic_position);
		Monster->Position().set(NET_STATE.physic_position); // we need it?

		Monster->NET_A.clear();
		Monster->m_bInterpolate = false;
		Monster->m_bSkipCorrectionPrediction = false;
	}

	// play sound
	if (NET_STATE.HasSoundToPlay)
	{
		Monster->sound().play(NET_STATE.SoundType);
	}
	else if (NET_STATE.HasSoundToPlayDelay)
	{
		Monster->sound().play(NET_STATE.SoundType, 0, 0, NET_STATE.sound_delay * 1000);
	}

	// apply animation
	Monster->ApplyAnimation(NET_STATE.u_motion_idx, 0, NET_STATE.HasAnimNoLoop);

	Monster->setVisible(TRUE);
	Monster->setEnabled(TRUE);
}

void CBaseMonster_Net_State::state_write(NET_Packet* P)
{
	P->w_vec3_bits(NET_STATE.physic_position);
 
	P->w_bits(NET_STATE.HasPhysicSync, 1);
	P->w_bits(NET_STATE.HasAnimNoLoop, 1);
	P->w_bits(NET_STATE.HasCustomFlag, 1);
	P->w_bits(NET_STATE.HasSoundToPlay, 1);
	P->w_bits(NET_STATE.HasSoundToPlayDelay, 1);
	P->w_bits(NET_STATE.physic_enabled, 1);

 	// Health
	P->w_bits(NET_STATE.isAlive, 1);
	P->w_bits_float_q8(NET_STATE.health, 0, 1);

	// HPB
	P->w_bits_float_q8(NET_STATE.fv_direction.yaw, 0, PI_MUL_2);
	P->w_bits_float_q8(NET_STATE.fv_direction.pitch, 0, PI_MUL_2);
	P->w_bit_flush();

	// Основные
	
	P->w_u16(NET_STATE.u_motion_idx);

	// Дополнительные
	if (NET_STATE.HasCustomFlag)
		P->w_u8(NET_STATE.custom_flag);

	if (NET_STATE.HasSoundToPlay)
		P->w_u8(NET_STATE.SoundType);

	if (NET_STATE.HasSoundToPlayDelay)
	{
		P->w_u8(NET_STATE.SoundType);
		P->w_u16(NET_STATE.sound_delay);
	}
}

void CBaseMonster_Net_State::state_read(NET_Packet* P)
{
	P->r_vec3_bits(NET_STATE.physic_position);

	P->r_bits(NET_STATE.HasPhysicSync, 1);
	P->r_bits(NET_STATE.HasAnimNoLoop, 1);
	P->r_bits(NET_STATE.HasCustomFlag, 1);
	P->r_bits(NET_STATE.HasSoundToPlay, 1);
	P->r_bits(NET_STATE.HasSoundToPlayDelay, 1);
	P->r_bits(NET_STATE.physic_enabled, 1);

 	// Health
 	P->r_bits(NET_STATE.isAlive, 1);
	P->r_bits_float_q8(NET_STATE.health, 0, 1);
 
	// HPB
 	P->r_bits_float_q8(NET_STATE.fv_direction.yaw, 0, PI_MUL_2);
	P->r_bits_float_q8(NET_STATE.fv_direction.pitch, 0, PI_MUL_2);
  	P->r_bit_align();

	// Основные
	P->r_u16(NET_STATE.u_motion_idx);

	// Дополнительные
	if (NET_STATE.HasCustomFlag)
		P->r_u8(NET_STATE.custom_flag);

	if (NET_STATE.HasSoundToPlay)
		NET_STATE.SoundType = P->r_u8();

	if (NET_STATE.HasSoundToPlayDelay)
	{
		NET_STATE.SoundType   = P->r_u8();
		NET_STATE.sound_delay = P->r_u16();
	}
}
 
// Sync States
bool CBaseMonster_Net_State::SyncActive()
{
	return Monster->g_Alive();
}

bool CBaseMonster_Net_State::SyncGlobal()
{
	return isGlobalUpdate;
}