////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_pair.cpp
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation pair
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma warning(disable:4995)

#include "stalker_animation_pair.h"
#include "stalker_animation_manager.h"
#include "../xrEngine/motion.h"
#include "ai_debug.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/ai_monsters_anims.h"
#include "animation_movement_controller.h"
#include <malloc.h>

void CStalkerAnimationPair::synchronize		(IKinematicsAnimated *skeleton_animated, const CStalkerAnimationPair &stalker_animation) const
{
	if (!blend())							return;
 	if (animation().slot > 4 || animation().idx > 10000)				return;

	CMotionDef				*motion0 = skeleton_animated->LL_GetMotionDef(animation());
 	if (!motion0)							return;
	if (!(motion0->flags & esmSyncPart))	return;
 	if (!stalker_animation.blend())			return;

	CMotionDef				*motion1 = skeleton_animated->LL_GetMotionDef(stalker_animation.animation());
	if (!motion1)							return;
  	if (!(motion1->flags & esmSyncPart))	return;

	blend()->timeCurrent	= stalker_animation.blend()->timeCurrent;
}

 
void CStalkerAnimationPair::play_global_animation	(IKinematicsAnimated *skeleton_animated, PlayCallback callback, const u32 &bone_part,
	const bool &use_animation_movement_control, const bool &local_animation, bool mix_animations)
{
	m_blend				= 0;
 
	if (m_target_matrix)
		m_object->target_matrix = *m_target_matrix;

	for (u16 i=0; i<MAX_PARTS; ++i) 
	{
#ifdef USE_HEAD_BONE_PART_FAKE
		if (!(bone_part & (1 << i)))
			continue;
#endif

		CBlend			*blend = 0;
		if (!m_blend) 
		{
			blend		= skeleton_animated->LL_PlayCycle(i, animation(), mix_animations ? TRUE : FALSE, callback, m_object);
			
			if (blend && !m_blend)
				m_blend	= blend;

			if ( use_animation_movement_control || this->use_animation_movement_control(skeleton_animated, animation())) 
			{
				m_object->create_anim_mov_ctrl( blend, m_target_matrix, local_animation);
			}
			else 
			{
				if (m_object->animation_movement() && m_global_animation)
					m_object->animation_movement()->stop	();
			}
		}
		else
			skeleton_animated->LL_PlayCycle	( i, animation(), mix_animations ? TRUE : FALSE, 0, 0 );
	}
}

void CStalkerAnimationPair::play			(IKinematicsAnimated *skeleton_animated, PlayCallback callback, const bool &use_animation_movement_control, const bool &local_animation, bool continue_interrupted_animation, const u32 &bone_part, bool mix_animations)
{
	VERIFY					(animation());
	if (actual()) 
	{
  		m_just_started		= false;
 		return;
	}
 
 	if (animation() != m_array_animation) 
	{
		m_array_animation.invalidate	();
		m_array							= 0;
	}

 	m_just_started			= true;
 	skeleton_animated->SetNPC(true);
	float				pos = 0.f;

 	if (animation().idx > 10000 || animation().slot > 4)
	{
	//	Msg("! [AI_Stalker] Animation Slot: %u | idx: %u", animation().slot, animation().idx);
		return;
	}

	if (!global_animation()) 
	{
 		// here we should know if it is a head
		// ugly way to find this out :-(
		// fix it in the future
		if (m_step_dependence && m_object->animation_movement())
			m_object->animation_movement()->stop();

		
		if (m_step_dependence && continue_interrupted_animation)
		{
			VERIFY			(!m_blend || !fis_zero(m_blend->timeTotal));
			if (m_step_dependence && m_blend)
				pos			= fmod(m_blend->timeCurrent,m_blend->timeTotal)/m_blend->timeTotal;
		}
		
		m_blend				= skeleton_animated->PlayCycle( animation(), TRUE, callback, m_object );

		if (m_step_dependence && continue_interrupted_animation)
		{
			if (m_object->animation().standing()) 
				pos			= 0.5f;

			if (m_blend)
				m_blend->timeCurrent = m_blend->timeTotal*pos;
		}
	}
	else
		play_global_animation	(skeleton_animated,callback,bone_part,use_animation_movement_control, local_animation, mix_animations);
	
	m_actual				= true;

	if (m_step_dependence)
		m_object->CStepManager::on_animation_start(animation(),blend());

	m_object->OnAnimationChanged(this, animation(), mix_animations); // script stuff
}

void CStalkerAnimationPair::select_animation(const ANIM_VECTOR &array, const ANIMATION_WEIGHTS *weights)
{
	if (!weights) 
	{
		m_array_animation	= array[::Random.randI(array.size())];
 		return;
	}

	float					accumulator = 0.f;
	ANIMATION_WEIGHTS::const_iterator	I = weights->begin(), B = I;
	ANIMATION_WEIGHTS::const_iterator	E = weights->end();
	
	u32						array_size = array.size();
	if (array_size < weights->size())
		E					= B + array_size;

	for ( ; I != E; ++I)
		accumulator			+= *I;

	float					chosen = ::Random.randF()*accumulator;
	accumulator				= 0.f;
	for (I = B; I != E; ++I) {
		if ((accumulator + *I) >= chosen)
			break;

		accumulator			+= *I;
		continue;
	}
	m_array_animation		= array[I - B];
}

MotionID CStalkerAnimationPair::select	(const ANIM_VECTOR &array, const ANIMATION_WEIGHTS *weights)
{
	VERIFY					(!array.empty());

	if (m_array == &array) {
		VERIFY				(animation());
		return				(animation());
	}

	m_array					= &array;
	select_animation		(array,weights);
	return					(m_array_animation);
}

void CStalkerAnimationPair::on_animation_end	()
{
	make_inactual				();
	m_blend						= 0;

	if (m_callbacks.empty()) return;

	u32							callback_count = m_callbacks.size();
	typedef buffer_vector<CALLBACK_ID>	Callbacks;
	Callbacks callbacks			(
		_alloca(callback_count*sizeof(Callbacks::value_type)),
		callback_count,
		m_callbacks.begin(),
		m_callbacks.end()
	);
	Callbacks::const_iterator	i = callbacks.begin();
	Callbacks::const_iterator	e = callbacks.end();
	for ( ; i != e; ++i)
		(*i)					();
}

void CStalkerAnimationPair::target_matrix			(Fvector const &position, Fvector const &direction)
{
	m_target_matrix_impl.rotation	(direction, Fvector().set(0.f, 1.f, 0.f));
	m_target_matrix_impl.c			= position;
	m_target_matrix					= &m_target_matrix_impl;
}

bool CStalkerAnimationPair::use_animation_movement_control	(IKinematicsAnimated *skeleton_animated, MotionID const &motion_id) const
{
	CMotionDef	*motion_def = skeleton_animated->LL_GetMotionDef( motion_id );
	VERIFY		( motion_def );
	return		((motion_def->flags & esmRootMover) == esmRootMover);
}

void CStalkerAnimationPair::reset							()
{
	m_animation.invalidate		();
	m_blend						= 0;
	m_actual					= true;
	m_array						= 0;
	m_array_animation.invalidate();
}