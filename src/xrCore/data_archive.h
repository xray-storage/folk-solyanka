#pragma once

#include "_chunk_pipeline.h"

struct DescriptData
{
	u32 crc;
	u32 ptr;
	u32 size_real;
	u32 size_compressed;
	string_path file_path;
};

template <class TSink>
static __forceinline void _xr_toc_encode_entry(TSink& sink, const DescriptData& d)
{
	u32 mc = d.crc;
	u32 mr = d.size_real;
	u32 mp = d.ptr;
	u32 ms = d.size_compressed;
	_xr_mix_entry_fields(mc, mr, mp, ms);

	u32 nlen = xr_strlen(d.file_path);
	u16 nlen16 = u16(nlen);
	u16 nlen_mask = u16(((mc ^ mp) >> 3) & 0xFFFFu);
	u16 nlen_enc = u16(nlen16 ^ nlen_mask);

	sink.w(&mc, 4);
	sink.w(&mr, 4);
	sink.w(&mp, 4);
	sink.w(&ms, 4);
	sink.w(&nlen_enc, 2);
	if (nlen)
		sink.w(d.file_path, nlen);
}

static __forceinline const u8* _xr_toc_decode_entry(const u8* p, const u8* end, DescriptData& out)
{
	if (p + 18 > end) return nullptr;

	u32 mc, mr, mp, ms;
	memcpy(&mc, p +  0, 4);
	memcpy(&mr, p +  4, 4);
	memcpy(&mp, p +  8, 4);
	memcpy(&ms, p + 12, 4);
	u16 nlen_enc;
	memcpy(&nlen_enc, p + 16, 2);

	u16 nlen_mask = u16(((mc ^ mp) >> 3) & 0xFFFFu);
	u16 nlen16 = u16(nlen_enc ^ nlen_mask);
	u32 nlen = nlen16;

	if (p + 18 + nlen > end) return nullptr;
	if (nlen >= sizeof(out.file_path)) return nullptr;

	_xr_unmix_entry_fields(mc, mr, mp, ms);
	out.crc = mc;
	out.size_real = mr;
	out.ptr = mp;
	out.size_compressed = ms;

	if (nlen) memcpy(out.file_path, p + 18, nlen);
	out.file_path[nlen] = 0;

	return p + 18 + nlen;
}
