//
#pragma once
#include "UIEditBox.h"
 
class CUIMPPlayerName : public CUIEditBox
{
private:
	typedef			CUIEditBox		inherited;

public:
					CUIMPPlayerName	() {};
	virtual			~CUIMPPlayerName() {};

	virtual void	OnFocusLost		();

};
  