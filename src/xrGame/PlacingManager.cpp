#include "StdAfx.h"
#include "PlacingManager.h"
#include "HUDManager.h"
#include "Level.h"

#include "game_sv_freemp.h"
#include "xr_level_controller.h"
#include "ui_base.h"
#include "UICursor.h"
#include "dinput.h"


CPlacingManager::PlacingOffsets placing_data;

/* Moving XZ, Moving Y, RotateY to Placing Object */
Fvector posRQ()
{
	Fvector3 pos, dir;
	float range;
	pos.set(Device.vCameraPosition);
	dir.set(Device.vCameraDirection);

	collide::rq_result& RQ = HUD().GetCurrentRayQuery();

	if (RQ.O)		return Fvector(RQ.O->Position());

	range = RQ.range;
	dir.normalize();

	Fvector madPos;
	madPos.mad(pos, dir, range);
	return madPos;
}

float PositionDistance()
{
	// Можно вернуть Индекс TRI для уровня ! (но не U, V)  cfrom_collide может и вернет (не смотрел данный класс глубоко ! )
	collide::rq_result& RQ = HUD().GetCurrentRayQuery();
	return RQ.range;
}

Fquaternion  RotateAround(Fvector3 v, float angle)
{
	auto q = Fquaternion();
	q.w = _cos(angle / 2);
	q.x = v.x * _sin(angle / 2);
	q.y = v.y * _sin(angle / 2);
	q.z = v.z * _sin(angle / 2);

	q.normalize();
	return q;
}

Fmatrix GetNewPositionFromCamera(bool AlighActor)
{
	Fvector cam_pos;
	Fvector cam_dir;
	cam_pos = Device.vCameraPosition;     // Позиция камеры 
	cam_dir = Device.vCameraDirection;    // Напраление камеры
	float dist = PositionDistance();		  // дистанция до цели

	// -----------------------------------------------------------------
	// Вычисляем мировую позицию точки, куда смотрит камера
	// -----------------------------------------------------------------
	Fvector pos; pos.mad(cam_pos, cam_dir, dist);

	// -----------------------------------------------------------------
	// Если режим выравнивания по актору (игроку)
	// -----------------------------------------------------------------
	Fmatrix transform;
	if (AlighActor) // С выравниваем на камеру 
	{
		// Yaw камеры
		float yaw = cam_dir.getH();

		// base_rot и rotation_offset заданы в градусах
		// Переводим их в радианы и прибавляем к текущему углу взгляда
		float base_rot = (placing_data.BaseRotation + placing_data.Rotation_offset);
		float CalculatedRotation = yaw + ((base_rot * PI) / 180);

		// Для того чтобы смотрело на игрока коробка иле стул  !
		auto R = RotateAround(Fvector().set(0, 1, 0), CalculatedRotation);
		transform.rotation(R);

		// Меняем положение
		float c = _cos(yaw);
		float s = _sin(yaw);

		// Поворот вектора вокруг оси Y:
		// Это стандартная формула вращения вектора в 2D (XZ плоскость)
		float rotated_x = placing_data.location_offset.x * c - placing_data.location_offset.z * s;
		float rotated_z = placing_data.location_offset.x * s + placing_data.location_offset.z * c;

		// Создаём итоговый offset-вектор
		Fvector offset;
		offset.set(
			rotated_x,								// новый X после поворота
			placing_data.location_offset.y,			// Y не меняется (вертикаль)
			rotated_z								// новый Z после поворота
		);

		// Добавляем смещение к вычисленной точке
		pos.add(offset);
		transform.translate_over(pos);	// Важно translate_over а не просто translate(Он затерает HPB)
	}
	else // Выравнивание на surface 
	{
		// Нету пока релизации 
	}

	return transform;

}
 
/* Create functions */
void CPlacingManager::CreateObjectForPlacing(shared_str section)
{
	if (!pSettings->section_exist(section)) return;

	Msg("Crate Placing Model: %s", *section);
	if (!visual_dummy) 		visual_dummy = new CDummyVisual();
	visual_dummy->CreateModel(section);
	visual_dummy->Show(true);

	m_state = StatePlacing::eStateIdle; 
}

void CPlacingManager::DeletePlacable()
{
	m_state = StatePlacing::eStateOff;

	if (!visual_dummy)return;

	visual_dummy->Show(false);
	xr_delete(visual_dummy);
	visual_dummy = nullptr;

	placing_data.Reset();
}

/* Controls, Apply Object Place */
void CPlacingManager::PlaceApply()
{
 	if (!visual_dummy) return;

	Fbox box = visual_dummy->BoundingBox();

	// Получаем центер модели (не в мировых кординатах)
	Fvector center, dimantion;
	box.get_CD(center, dimantion);

	// Переводим в мировые
	center.add(visual_dummy->XFORM().c);

	// Чуть меньше размер бокс для коллайда (а то все равно при установки колайдится)
	dimantion.mul(0.9f);

	// Боксовый коллайдер ! (в Lua варианте хрень с кучей запросов по RayQuary !)
	// RayQuary Выполнятеся с полным обходом дерева !

	// А в этом варианте идет простое сравнение бокса с деревом 1 раз
	// xrc.box_options(CDB::OPT_FULL_TEST);
	// xrc.box_query(Level().ObjectSpace.GetStaticModel(), center, dimantion);
	// 
	// if (xrc.r_count() > 4 && isCheckCollision)
	// {
	// 	isBlockedByCollide = true;
 	// 	Msg("! To many collide for placing");
	// 	return;
	// }
	// xrc.r_clear();

	isBlockedByCollide = false;
	SendEventPlacing();

	DeletePlacable();
}
 
bool CPlacingManager::OnMouseMoved(int x, int y)
{
	// Блокируем движение для всего после этого стейта
	return m_state > eStateIdle;
}

bool CPlacingManager::OnControlsAction(int key, bool release)
{
	if (m_state == StatePlacing::eStateOff) return false; // не в состоянии установки обьекта  !

	switch (key)
	{
 		case DIK_ESCAPE:
		{
			DeletePlacable(); // Закрыть установку обьекта !
		}break;

		case MOUSE_1:
		{
			if (!release)
			{
				if (isShiftAction)
					m_state = m_state == StatePlacing::eStateIdle ? StatePlacing::eStateYDrag : m_state;
				else
					m_state = m_state == StatePlacing::eStateIdle ? StatePlacing::eStateXZDrag : m_state;
 			}
			else
			{
 				prev_offset = placing_data.location_offset;
				m_state = StatePlacing::eStateIdle;
				prev_position = {0, 0};
			}
		}break;

		case MOUSE_2:
		{
			if (!release)
			{
				m_state = m_state == StatePlacing::eStateIdle ? StatePlacing::eStateYRotate : m_state;
 			}
			else
			{
				prev_ratation = placing_data.Rotation_offset;
				m_state = StatePlacing::eStateIdle;
				prev_position = { 0, 0 };
			}
		}break;

		case DIK_LSHIFT:   { isShiftAction = !isShiftAction; } break;
 		case DIK_LCONTROL: { isFineControl = !isFineControl; } break;
		case DIK_LMENU:    { isSnapTogle = !isSnapTogle; } break;

		case DIK_F:
		{
 			PlaceApply();
 		}break;

		case kTOGGLE_ALIGN:
		{
			m_align = m_align == StateAlign::eStateCamera ? StateAlign::eStateSurface : StateAlign::eStateCamera;
 		}break;

		case kTOGGLE_PLACING:
		{
			isCheckCollision = !isCheckCollision;
		}break;

	};

	return true; // Блокируем все остальное !
}


/* Update Managers */
void CPlacingManager::UpdateControls()
{
	if (m_state == eStateIdle) return;
 
	POINT p; GetCursorPos(&p);

	Fvector2 CursorPos = {p.x, p.y};
 	if (prev_position.x == 0 && prev_position.y == 0)
		prev_position = CursorPos;
  
	// Это и так уже в DIFF
	Fvector2 mouse_pos = CursorPos;
	diff_x = (mouse_pos.x - prev_position.x);
	diff_y = -(mouse_pos.y - prev_position.y);
 
	if (isFineControl)
	{
		diff_x = diff_x / 10;
		diff_y = diff_y / 10;
 	}

	if (m_state == eStateXZDrag)
	{
		diff_x = diff_x / 200;
		diff_y = diff_y / 200;
 
		if (isSnapTogle)
		{
			if (abs(diff_x) > abs(diff_y))
				diff_y = 0;
			else
				diff_x = 0;
		}

		placing_data.location_offset = { prev_offset.x + diff_x, prev_offset.y, prev_offset.z + diff_y };
	}
	else if (m_state == eStateYDrag)
	{
		diff_y = diff_y / 200;
 
		placing_data.location_offset = { prev_offset.x, prev_offset.y + diff_y, prev_offset.z };
	}
	else if (m_state == eStateYRotate)
	{
		diff_x = diff_x / 2;
 
		placing_data.Rotation_offset = (u32)prev_ratation + diff_x;

		if (isSnapTogle)
		{
			auto rot = placing_data.Rotation_offset;
 			int n = 15;
			u32 rID = u32(rot) % n;
 			placing_data.Rotation_offset = rID > n / 2 ? rot + n - rID : rot - rID;
		}
	}
}

void CPlacingManager::UpdatePlaceble()
{
	if (m_state == eStateOff) return;
	if (!visual_dummy) return;

	// if (m_state == eStateIdle)
	{
		Fmatrix XFORM = GetNewPositionFromCamera(StateAlign::eStateCamera == m_align);
		Fvector HPB;
		XFORM.getHPB(HPB);
		visual_dummy->UpdateDirection(HPB);
		visual_dummy->UpdatePosition(XFORM.c);

 		Fbox BoxCollide;
		Fvector Center;
		visual_dummy->Center(Center);
		visual_dummy->Radius();
	}
	 
	// Updating Controlls
  	UpdateControls();
 	OnRender();
}
 
/* Sending, Reciving data */
void CPlacingManager::SendEventPlacing()
{
	if (!visual_dummy) return;

	Msg("Sending Event !");
	NET_Packet PSend;
 	Game().u_EventGen(PSend, GE_GAME_EVENT, -1);
	PSend.w_u16 (GAME_EVENT_PLACE_OBJECT);
	PSend.w_stringZ(visual_dummy->cNameSect());
	PSend.w_vec3(visual_dummy->Position());
	
	Fvector Angle;
	visual_dummy->XFORM().getXYZ(Angle);
	PSend.w_vec3(Angle);
	Level().Send(PSend);
}

/* TODO Сделать окно вывода текущих действий (Типа как в Adjecent Item ) */

char * StatePlacing_s[5] =
{
	"eStateOff",
	"eStateIdle",
	"eStateXZDrag",
	"eStateYDrag",
	"eStateYRotate"
};

char * StateAlign_s[2] =
{
	"eStateCamera ",
	"eStateSurface"
};

void CPlacingManager::OnRender()
{
	// TODO Text Rendering to Controls parrams !

	if (m_state != eStateOff) 
	{
 		CGameFont* font = UI().Font().pFontLetterica16Russian;

		font->SetAligment(CGameFont::alLeft);
		font->SetHeightI(0.019f);
		font->OutSet(25, 25);
		font->SetColor(color_rgba(100, 50, 255, 255));
 		font->OutNext("Placing Mode Activated: ");
		 
		// States Info
		font->SetColor(color_rgba(0, 255, 0, 255));
		font->OutNext("	  isShiftAction:		%s", isShiftAction ? "true" : "false");
		font->OutNext("	  isFineControl:		%s", isFineControl ? "true" : "false");
		font->OutNext("	  isSnapTogle:			%s", isSnapTogle  ?  "true" : "false");
		font->OutNext("	  isCheckCollision:		%s", isCheckCollision ? "true" : "false");
		font->OutNext("	  State Align:			%s", StateAlign_s[m_align]);
		font->OutNext("	  State Placing:		%s", StatePlacing_s[m_state]);
		font->OutNext("");

		// Offsets Info
		font->SetColor(color_rgba(255, 0, 0, 255));
		font->OutNext( "Offset XYZ: {%f, %f, %f} ", VPUSH( placing_data.location_offset ));
		font->OutNext( "Rotation:	 {%f} ", placing_data.Rotation_offset);
		font->OutNext( "BaseRotation:{%f} ", placing_data.BaseRotation);

		font->OutNext( "Mouse Diff:	{%f, %f} ", diff_x, diff_y);

		font->OutNext( "Blocked by collide: %s", isBlockedByCollide ? "true" : "false");
		font->OutNext( "");

		font->SetColor(color_rgba(0, 255, 0, 255));
		font->OutNext("Keys: ");
		font->OutNext("	  Key F to place");
		font->OutNext("	  Key Mouse1 + Shift to offseting XZ");
		font->OutNext("	  Key Mouse1		   to offseting Y");
		font->OutNext("	  Key Mouse2		   to rotate Y");
		
 		
		font->OnRender();
	}
}