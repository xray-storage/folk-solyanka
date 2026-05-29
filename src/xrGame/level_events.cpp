#include "stdafx.h"
#include "level_events.h"

#include "Level.h"
#include "game_cl_freemp.h"
#include "script_engine.h"
#include "../xrServerEntities/xrServer_Objects_ALife_Monsters.h"

level_events::level_events()
{
    shedule.t_min = 10;
    shedule.t_max = 30;
	Engine.Sheduler.Register(this, TypeShedule::eTypeAlways);
}

level_events::~level_events()
{
    shedule_unregister(); 
	Level().event_functors.clear();
}

float level_events::shedule_Scale()
{
	return  0.1f;
}


bool level_events::shedule_Needed()
{
    return true;
}
 

void level_events::shedule_Update(u32 dt)
{
     ISheduled::shedule_Update(dt);
 
	game_cl_freemp* freemp = smart_cast<game_cl_freemp*>(Level().game);
	 
	//Апдейт Засинхреных AlifeObjects
	if (freemp && m_last_update_data < Device.dwTimeGlobal)
	{
		m_last_update_data = Device.dwTimeGlobal + 500;

		int Updated = 0;
  		for (auto obj : freemp->alife_objects)
		{
			if (obj.second == nullptr)				continue;

			//CSE_ALifeHumanStalker* stalker = smart_cast<CSE_ALifeHumanStalker*>(obj.second);
			//CSE_ALifeMonsterAbstract* monster = smart_cast<CSE_ALifeMonsterAbstract*>(obj.second);
			//CSE_ALifeLevelChanger* changer = smart_cast<CSE_ALifeLevelChanger*>(obj.second);

			CSE_ALifeOnlineOfflineGroup* group		= obj.second->cast_online_offline_group();
			CSE_ALifeSmartZone* zone				= obj.second->cast_smart_zone();
			
 			if (group || zone) // stalker || monster || changer || 
			{
				obj.second->update_CL();			  // Для вызова нужна функция в скрипте иле вылет	  (Поэтому чек на класс)
				Updated++;
			}
		}
	}

	for (auto name_f : Level().event_functors)
	{
		SafeFunctor<void> update;
		bool has_functor = ai().script_engine().functor(name_f.c_str(), update);
		if (has_functor)
		{
			try
			{			
				update(Device.dwTimeGlobal);
			}
			catch (...)
			{
				Msg("--- Crushed Update Event [%s]", name_f.c_str());
 			}
		}
		else
			Msg("--- Не найден скрипт (%s)", name_f.c_str());
	}

}
