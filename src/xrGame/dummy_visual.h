#pragma once
#include "GameObject.h"

class CDummyVisual : public CGameObject
{
public:
	CDummyVisual::CDummyVisual();
	CDummyVisual::~CDummyVisual();
 
	void CreateModel(shared_str section);
	void CreateModelV(shared_str visual);

	void UpdatePosition(Fvector& Pos);
	void UpdateDirection(Fvector& HPB);

	void UpdateVisual(shared_str visual);

	void Show(bool status);
};