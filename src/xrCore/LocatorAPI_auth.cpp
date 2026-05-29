#include "stdafx.h"
#pragma hdrstop

struct	auth_options	{
	xr_vector<shared_str>				ignore;
	xr_vector<shared_str>				important;
};

void	auth_entry		(void* p)
{
	FS.auth_runtime		(p);
}

void	CLocatorAPI::auth_generate		(xr_vector<shared_str>&	ignore, xr_vector<shared_str>&	important)
{
	auth_options*	_o	= xr_new<auth_options>	();
	_o->ignore			= ignore	;
	_o->important		= important	;

	FS.auth_runtime		(_o);
}

u64		CLocatorAPI::auth_get			()
{
	m_auth_lock.lock	()	;
	m_auth_lock.unlock	()	;
	return	m_auth_code		;
}

void	CLocatorAPI::auth_runtime		(void*	params)
{
	m_auth_lock.lock()	;
	auth_options*		_o	= (auth_options*)	params	;

	CMemoryWriter			writer;
	pSettingsAuth->save_as	(writer);
	m_auth_code				= crc32(writer.pointer(), writer.size());
 
	bool				do_break = false;
	{
		for (files_it it = m_files.begin(); it!=m_files.end(); ++it) {
			const file&	f	=	*it;

			// test for skip
			BOOL	bSkip	=	FALSE;
			for (u32 s=0; s<_o->ignore.size(); s++) {
				if (strstr(f.name,_o->ignore[s].c_str()))	
					bSkip	=	TRUE;
			}

			if (bSkip)
				continue;

			// test for important
			for (s=0; s<_o->important.size(); s++) {
				if ((f.size_real != 0) && strstr(f.name,_o->important[s].c_str())) {
					// crc for file				
					IReader*	r	= FS.r_open	(f.name);
					if (!r) {
						do_break	= true;
						break;
					}
					u32 crc			= crc32		(r->pointer(),r->length());
					FS.r_close		(r);
					m_auth_code	^=	u64(crc);
				}
			}
		
			if (do_break)
				break;
		}
	}

	xr_delete			(_o);

	m_auth_lock.unlock	()	;
}
