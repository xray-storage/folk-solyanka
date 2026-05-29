#pragma once

#include <mutex>

enum TypeShedule
{
	eTypeAlways		= 0,
	eTypeRT			= 1,
	eTypeLua		= 2,
 	eTypeZones		= 3
};

class	ISheduled 
{
public:
 	struct 
	{
		std::atomic<bool>			destroy_relcase;
		u32				t_min		;		// minimal bound of update time (sample: 20ms)
		u32				t_max		;		// maximal bound of update time (sample: 200ms)
		u32				b_locked	;
		TypeShedule		e_object_type = eTypeLua;
	}	
	shedule;

				ISheduled				();
	virtual ~	ISheduled				();

	void								shedule_register	();
	void								shedule_unregister	();

	virtual	shared_str					shedule_Name		() const	{ return shared_str("unknown"); };
	virtual bool						shedule_Needed()				= 0;
	virtual float						shedule_Scale()					= 0;
	virtual void						shedule_Update					(u32 dt);



	virtual void						shedule_update_mt(u32 dt);
	virtual void						shedule_update_script(u32 dt);
 
	virtual bool						isCustomZones() { return false; }; 
	virtual bool						isNPC() { return false; };
};
  