#include "stdafx.h"
#include "Compressor_ZLIB.h"

Compress_zlib CompressZLIB;
Compress_zlib::Compress_zlib() {}
Compress_zlib::~Compress_zlib() {}

extern int CompressionLevel = 1;

bool Compress_zlib::CompressPacket(NET_Packet& Punc, NET_Packet& Pcmp)
{
	size_t max_compressed_size = 0;
	max_compressed_size = zng_compressBound(Punc.B.count);
 	Pcmp.B.convert_to_big(max_compressed_size);

	int zng = zng_compress2(Pcmp.B.get_data(), &max_compressed_size, Punc.B.get_data(), Punc.B.count, CompressionLevel);
	if (zng != Z_OK)
		return false;

	Pcmp.B.count = max_compressed_size;
	return true;
}

bool Compress_zlib::DecompressPacket(NET_Packet& Punc, NET_Packet& Pcmp)
{
	size_t Compressed	= Pcmp.B.count;
	size_t Real			= Punc.B.count;
	Punc.B.convert_to_big(Real);

	int Ret = zng_uncompress2(Punc.B.get_data(), &Real, Pcmp.B.get_data(), &Compressed);
	if (Ret != Z_OK)
	{
		Punc.B.count = 0;
		return false;
	}

	return true;
}

