#pragma once

#include "xrCore/net_utils.h"
#include "zlib/zlib-ng.h"

extern int CompressionLevel;

class Compress_zlib
{
public:
	Compress_zlib();
	~Compress_zlib();

	bool CompressPacket(NET_Packet& Punc, NET_Packet& Pcmp);
	bool DecompressPacket(NET_Packet& Punc, NET_Packet& Pcmp);
};

extern Compress_zlib CompressZLIB;