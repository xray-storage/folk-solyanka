#include "stdafx.h"
#include "Level.h"
#include "Compressor_ZLIB.h"

void CLevel::ProcessCompressedUpdate(NET_Packet& P, u16 const type_packet)
{
 	if (type_packet == M_COMPRESSED_UPDATE_OBJECTS)
	{
		u16 USize, PSize;
		P.r_u16(USize);	// Size Original
		P.r_u16(PSize);	// Size Compressed

		NET_Packet Packed; 
		Packed._read_other(P, PSize);
 
		NET_Packet unpacked;
		unpacked.B.count = USize;
		if (CompressZLIB.DecompressPacket(unpacked, Packed))
 			Objects.net_ImportList(&unpacked);
	}
	else
 		Objects.net_ImportList(&P);
}
 