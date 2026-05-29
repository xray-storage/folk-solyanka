#include "stdafx.h"
#include "Actor.h"
#include "Weapon.h"
#include "Inventory.h"
#include "HudItem.h"
#include "Level.h"
#include "Artefact.h"

void CActor::SyncActiveSlot(NET_Packet& P)
{
	if (!g_Alive() || !Level().CurrentControlEntity())		return;
	if (Level().CurrentControlEntity()->ID() == ID())		return;

	u16 ActiveSlot;
	u16 ActiveItem;
	P.r_u16(ActiveSlot);
	P.r_u16(ActiveItem);
 	
	if (inventory().GetActiveSlot() != ActiveSlot)
		inventory().SetActiveSlot(ActiveSlot);

 	if (ActiveSlot == NO_ACTIVE_SLOT)		return;

	CInventoryItem* ActiveSlotItem = smart_cast<CInventoryItem*> (inventory().ActiveItem());
	if (inventory().ItemFromSlot(ActiveSlot) == nullptr || inventory().ItemFromSlot(ActiveSlot) != ActiveSlotItem)
	{
		bool NotCorrectItem = ActiveSlotItem && ActiveSlotItem->object().ID() != ActiveItem;
		if (NotCorrectItem || !ActiveSlotItem)
		{
			CGameObject* game_object = smart_cast<CGameObject*>(Level().Objects.net_Find(ActiveItem));
			CInventoryItem* itemINV = game_object->cast_inventory_item();
			if (itemINV && itemINV->parent_id() == ID())
				inventory().Slot(ActiveSlot, itemINV, true, true);
		}
	}
 	
	CWeapon* Weapon = smart_cast<CWeapon*> (Level().Objects.net_Find(ActiveItem));
	CArtefact* Artefact = smart_cast<CArtefact*>(Level().Objects.net_Find(ActiveItem));
	if (Weapon)
		Weapon->OnUpdateActiveSlot(P);

	if (Artefact)
  		Artefact->SetState(P.r_u32());
}

void CActor::SyncPacketSlot()
{
	if (inventory().ActiveItem())
	{
		CWeapon* weapon = smart_cast<CWeapon*> (inventory().ActiveItem());
		if (weapon != nullptr)
		{
			NET_Packet packet;
			packet.w_begin(M_CL_UPDATE_ACTIVE_SLOT);
			packet.w_u16(ID());
			packet.w_u16(inventory().GetActiveSlot());
			packet.w_u16(u16(weapon->object_id()));
			weapon->WriteUpdateActiveSlot(packet);
			Level().Send(packet, net_flags(FALSE));
			return;
		}

		CArtefact* art = smart_cast<CArtefact*> (inventory().ActiveItem());
		if (art != nullptr)
		{
			NET_Packet packet;
			packet.w_begin(M_CL_UPDATE_ACTIVE_SLOT);
			packet.w_u16(ID());
			packet.w_u16(inventory().GetActiveSlot());
			packet.w_u16(u16(art->object_id()));
			packet.w_u32(art->GetState());
			Level().Send(packet, net_flags(FALSE));
		}
	}
}
