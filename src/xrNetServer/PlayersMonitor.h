#pragma once
#include "net_shared.h"
#include "NET_Common.h"
#include "../xrCore/fastdelegate.h"

#include <shared_mutex>

class IClient;

class PlayersMonitor
{
private:
	typedef xr_vector<IClient*>	players_collection_t;

	players_collection_t		net_Players;
	players_collection_t		net_Players_disconnected;

	bool						now_iterating_in_net_players;
	bool						now_iterating_in_net_players_disconn;

public:
	xrCriticalSection			csPlayers;

	PlayersMonitor()
	{
	}

	template<typename ActionFunctor>
	void ForEachClientDo(ActionFunctor& functor)
	{
		for (auto& PL : getPlayers())
			functor(PL);
	}

	void ForEachClientDo(fastdelegate::FastDelegate1<IClient*, void>& fast_delegate)
	{
		for (auto& PL : getPlayers())
			fast_delegate(PL);
	}

	template<typename SearchPredicate, typename ActionFunctor>
	u32	ForFoundClientsDo(SearchPredicate const& predicate, ActionFunctor& functor)
	{
		u32 ret_count = 0;

		auto& Players = getPlayers();
		players_collection_t::iterator temp_iter = std::find_if(Players.begin(), Players.end(), predicate);

		while (temp_iter != Players.end())
		{
			functor(*temp_iter);
			temp_iter = std::find_if(++temp_iter, Players.end(), predicate);
		}

		return ret_count;
	}

	template<typename SearchPredicate>
	IClient* GetFoundClient(SearchPredicate const& predicate)
	{
		auto& Players = getPlayers();


		IClient* ret_client = NULL;
		players_collection_t::iterator client_iter = std::find_if(Players.begin(), Players.end(), predicate);
		if (client_iter != Players.end())
		{
			ret_client = *client_iter;
		}

		return ret_client;
	}

	u32			ClientsCount()
	{
		return getPlayers().size();
	}

	// ADD REMOVE From List (need locks write)

	players_collection_t getPlayers()	// THREAD SAFE BUFFER (DEAD LOCKS leave)
	{
		players_collection_t collection;
		csPlayers.lock();
		collection = net_Players;
		csPlayers.unlock();
		return collection;
	}

	void		AddNewClient(IClient* new_client)
	{
		csPlayers.lock();
		net_Players.push_back(new_client);
		csPlayers.unlock();
	}

	template<typename SearchPredicate>
	IClient* FindAndEraseClient(SearchPredicate const& predicate)
	{
		IClient* ret_client = NULL;

		// Section LOCK
		{
			now_iterating_in_net_players = true;

			csPlayers.lock();
			players_collection_t::iterator client_iter = std::find_if(net_Players.begin(), net_Players.end(), predicate);

			if (client_iter != net_Players.end())
			{
				ret_client = *client_iter;
				net_Players.erase(client_iter);
			}

			csPlayers.unlock();

			now_iterating_in_net_players = false;
		}
		return ret_client;
	}

};

//class PlayersMonitor
