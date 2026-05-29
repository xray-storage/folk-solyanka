#pragma once

#include "ISheduled.h"

enum TaskFunction
{
	eTypeOriginal,
	eTypeMT,
	eTypeScript
};

class	ENGINE_API	CSheduler
{
public:
	u32 mUpdateTimeLast = 0;
	std::function<void()>	m_update_alife;


	struct Item
	{
		u32			dwTimeForExecute;
		u32			dwTimeOfLastExecute;
		u32			dwTimeOfLastChackDistance;
		bool		Destroy;

		shared_str	scheduled_name;
		ISheduled* Object;
		u32			dwPadding;				// for align-issues
		u32			dwElapsed;

		IC bool		operator < (Item& I)
		{
			return dwTimeForExecute > I.dwTimeForExecute;
		}
	};

	struct	ItemReg
	{
		TypeShedule type;
		BOOL		REGISTRIED;
		ISheduled* Object;
	};

private:

	// Only Actor There
	xr_vector<Item>			Items[16];
	xr_vector<ItemReg>		Registration;



	ISheduled* m_current_step_obj;
	bool					m_processing_now;

	bool			processing_now = false;

	bool			ClearVector(xr_vector<CSheduler::Item>& vec, ISheduled* O);
	void			Push(Item& I);
	bool CSheduler::PopTop(xr_vector<Item>& vec, Item& out, u32 dwTime);

public:
	void			ProcessRealTime();
	void			ProcessStep(xr_vector<Item>& V, TaskFunction funct, bool use_skip);

	// Updaters
	void			Update();
	void			Cleanup();

	void			Register(ISheduled* A, TypeShedule type);
	void			Unregister(ISheduled* A);

	void			Initialize();
	void			Destroy();
};

