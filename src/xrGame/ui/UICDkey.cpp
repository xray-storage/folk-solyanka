
#include "stdafx.h"
#include "UICDkey.h"
#include "UILines.h"
#include "../../xrEngine/line_edit_control.h"
#include "../MainMenu.h"

#include "../../xrEngine/xr_IOConsole.h"
#include "player_name_modifyer.h"
#include <dinput.h>
#include "../xrCore/os_clipboard.h"

extern string64	gsCDKey;
LPCSTR AddHyphens( LPCSTR c );
LPCSTR DelHyphens( LPCSTR c );
 
 //=================================================================

void CUIMPPlayerName::OnFocusLost()
{
	inherited::OnFocusLost();
	if ( m_bInputFocus )
	{
		m_bInputFocus = false;
		GetMessageTarget()->SendMessage(this, EDIT_TEXT_COMMIT, NULL);
	}
}
