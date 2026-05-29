#include "StdAfx.h"

// helper functions --------------------------------------------
/*
bool valid_saved_game_name(LPCSTR file_name)
{
	LPCSTR		I = file_name;
	LPCSTR		E = file_name + xr_strlen(file_name);
	for ( ; I != E; ++I) {
		if (!strchr("/\\:*?\"<>|^()[]%",*I))
			continue;

		return	(false);
	};

	return		(true);
}

void get_files_list( xr_vector<shared_str>& files, LPCSTR dir, LPCSTR file_ext )
{
	VERIFY( dir && file_ext );
	files.clear();

	FS_Path* P = FS.get_path( dir );
	P->m_Flags.set( FS_Path::flNeedRescan, TRUE );
	FS.m_Flags.set( CLocatorAPI::flNeedCheck, TRUE );
	FS.rescan_pathes();

	string512 fext;
	xr_strconcat( fext, "*", file_ext );

	FS_FileSet  files_set;
	FS.file_list( files_set, dir, FS_ListFiles, fext );
	u32 len_str_ext = xr_strlen( file_ext );

	FS_FileSetIt itb = files_set.begin();
	FS_FileSetIt ite = files_set.end();

	for( ; itb != ite; ++itb )
	{
		LPCSTR fn_ext = (*itb).name.c_str();
		VERIFY( xr_strlen(fn_ext) > len_str_ext );
		string_path fn;
		strncpy_s( fn, sizeof(fn), fn_ext, xr_strlen(fn_ext)-len_str_ext );
		files.push_back( fn );
	}
	FS.m_Flags.set( CLocatorAPI::flNeedCheck, FALSE );
}

#include "UIGameCustom.h"

class CCC_ALifeSave : public IConsole_Command {
public:
	CCC_ALifeSave(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void Execute(LPCSTR args)
	{
		if (!OnServer())
		{
			Msg("cannot make saved game OnClient SIDE :(");
			return;
		}

		Console->Execute("stat_memory");
		string_path				S, S1;

		S[0] = 0;

		if (OnServer())
		{
			strncpy_s(S, sizeof(S), args, _MAX_PATH - 1);
		}

		if (!xr_strlen(S)) {
			strconcat(sizeof(S), S, Core.UserName, " - ", "quicksave");
			NET_Packet			net_packet;
			net_packet.w_begin(M_SAVE_GAME);
			net_packet.w_stringZ(S);
			net_packet.w_u8(0);
			Level().Send(net_packet, net_flags(TRUE));
		}
		else
		{
			if (!valid_saved_game_name(S)) {
				Msg("! Save failed: invalid file name - %s", S);
				return;
			}

			NET_Packet			net_packet;
			net_packet.w_begin(M_SAVE_GAME);
			net_packet.w_stringZ(S);
			net_packet.w_u8(1);
			Level().Send(net_packet, net_flags(TRUE));
		}

		if (!g_dedicated_server)
		{		SDrawStaticStruct* _s = CurrentGameUI()->AddCustomStatic("game_saved", true);
				string512						save_name;
				xr_strconcat(save_name, CStringTable().translate("st_game_saved").c_str(), ": ", S);
				_s->wnd()->TextItemControl()->SetText(save_name);

				xr_strcat(S, ".dds");
				FS.update_path(S1, "$game_saves$", S);
				if (!g_dedicated_server)
					MainMenu()->Screenshot(IRender_interface::SM_FOR_GAMESAVE, S1);
		}

	}//virtual void Execute

	virtual void fill_tips			(vecTips& tips, u32 mode)
	{
		get_files_list				(tips, "$game_saves$", SAVE_EXTENSION);
	}

};//CCC_ALifeSave

class CCC_ALifeLoadFrom : public IConsole_Command {
public:
	CCC_ALifeLoadFrom(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void Execute( LPCSTR args )
	{
		string_path				saved_game;
		strncpy_s				(saved_game, sizeof(saved_game), args, _MAX_PATH - 1 );

		if (!ai().get_alife()) {
			Log						("! ALife simulator has not been started yet");
			return;
		}

		if (!xr_strlen(saved_game)) {
			Log						("! Specify file name!");
			return;
		}

		if (!CSavedGameWrapper::saved_game_exist(saved_game)) {
			Msg						("! Cannot find saved game %s",saved_game);
			return;
		}

		if (!CSavedGameWrapper::valid_saved_game(saved_game)) {
			Msg						("! Cannot load saved game %s, version mismatch or saved game is corrupted",saved_game);
			return;
		}

		if ( !valid_saved_game_name(saved_game) )
		{
			Msg						("! Cannot load saved game %s, invalid file name",saved_game);
			return;
		}

		if(MainMenu()->IsActive())
			MainMenu()->Activate(false);

		Console->Execute			("stat_memory");

		if (Device.Paused())
			Device.Pause			(FALSE, TRUE, TRUE, "CCC_ALifeLoadFrom");

		NET_Packet					net_packet;
		net_packet.w_begin			(M_LOAD_GAME);
		net_packet.w_stringZ		(saved_game);
		Level().Send				(net_packet,net_flags(TRUE));
	}

	virtual void fill_tips			(vecTips& tips, u32 mode)
	{
		get_files_list				(tips, "$game_saves$", SAVE_EXTENSION);
	}

};//CCC_ALifeLoadFrom

class CCC_LoadLastSave : public IConsole_Command {
public:
					CCC_LoadLastSave	(LPCSTR N) : IConsole_Command(N)
	{
		bEmptyArgsHandled		= true;
	}

	virtual void	Execute				(LPCSTR args)
	{
		string_path				saved_game = "";
		if ( args )
		{
			strncpy_s			(saved_game, sizeof(saved_game), args, _MAX_PATH - 1 );
		}


		if (saved_game && *saved_game)
		{
			xr_strcpy				(g_last_saved_game,saved_game);
			return;
		}

		if (!*g_last_saved_game) {
			Msg					("! cannot load last saved game since it hasn't been specified");
			return;
		}

		if (!CSavedGameWrapper::saved_game_exist(g_last_saved_game)) {
			Msg						("! Cannot find saved game %s",g_last_saved_game);
			return;
		}

		if (!CSavedGameWrapper::valid_saved_game(g_last_saved_game)) {
			Msg						("! Cannot load saved game %s, version mismatch or saved game is corrupted",g_last_saved_game);
			return;
		}

		if ( !valid_saved_game_name(g_last_saved_game) )
		{
			Msg						("! Cannot load saved game %s, invalid file name",g_last_saved_game);
			return;
		}

		string512				command;
		if (ai().get_alife())
		{
			xr_strconcat		(command, "load ", g_last_saved_game);
			Console->Execute	(command);
			return;
		}

		xr_strconcat				(command, "start server(", g_last_saved_game, "/single/alife/load)");
		Console->Execute		(command);
	}

	virtual void	Save				(IWriter *F)
	{
		if (!*g_last_saved_game)
			return;

		F->w_printf				("%s %s\r\n",cName,g_last_saved_game);
	}
};

*/
