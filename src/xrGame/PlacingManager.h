#pragma once

#include "dummy_visual.h"

class CPlacingManager
{
public:

	/* Structures, enums */
 	struct PlacingOffsets
	{
		// Позже сделаю контроль этого
		float	BaseRotation = 0;					// В градусах  (из LTX считываем)
		float   Rotation_offset = 0;				// В градусах (0-360)
		Fvector location_offset = { 0, 0, 0 };	// Смещение по осям

		void Reset()
		{
			BaseRotation = 0;
			Rotation_offset = 0;
			location_offset = { 0, 0, 0 };
		}
	};

	struct PlacedObject
	{
		shared_str section_name;
		Fvector Position;
		Fvector Direction;
	};

	enum StatePlacing
	{
		eStateOff = 0,
		eStateIdle = 1,
		eStateXZDrag = 2,
		eStateYDrag = 3,
		eStateYRotate = 4
	};

	enum StateAlign
	{
		eStateCamera = 1,
		eStateSurface = 2
	};

	/* initialize values */
	float diff_x = 0, diff_y= 0;

	bool isShiftAction = false;
	bool isFineControl = false;
	bool isSnapTogle = false;
	bool isCheckCollision = true;

	bool isBlockedByCollide = false;

	StatePlacing m_state = eStateOff;		// Активность данного менеджера
	StateAlign   m_align = eStateCamera;	// Выравнивание обьекта относительно камеры иле поверхности

	Fvector2 prev_position;					// Mouse XZ Position
	Fvector  prev_offset;					// Смещение по XYZ
	u32		 prev_ratation;					// Смещение угра поворота
  
	CDummyVisual* visual_dummy = nullptr;
 	xr_vector<PlacedObject> placed_registry;

	CPlacingManager::CPlacingManager() {
		prev_position = { 0,0 };
		prev_offset = { 0,0,0 }; 
		prev_ratation = 0;
	};
	CPlacingManager::~CPlacingManager() 
	{
		// Утечка памяти если неотгрузить !
		DeletePlacable(); 
 	};

	void CreateObjectForPlacing(shared_str section);
	void DeletePlacable();
 	void PlaceApply();

	// Controlls
  	bool OnControlsAction(int key, bool release);
	bool OnMouseMoved(int x, int y);

	// Update 
	void UpdatePlaceble();
	void UpdateControls();

	// Sending-Reciving Events
 	void SendEventPlacing(); 

	// OnRendering Text
 	void OnRender();
};