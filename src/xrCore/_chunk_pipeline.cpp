#include "stdafx.h"
#pragma hdrstop

#include "_chunk_pipeline.h"

namespace
{
	static const u32 _pp_salt[4] =
	{
		0x4F1B7C2Au,
		0x8D5E3091u,
		0x2B6FA45Cu,
		0xE3A29D17u,
	};

	static volatile LONG _pp_master_ready = 0;
	static u32 _pp_master_cache[4];

	static volatile LONG _pp_chunk_ready = 0;
	static u32 _pp_chunk_cache = 0;
}

void _xr_pipeline_master(u32 out_master[4])
{
	if (_pp_master_ready)
	{
		out_master[0] = _pp_master_cache[0];
		out_master[1] = _pp_master_cache[1];
		out_master[2] = _pp_master_cache[2];
		out_master[3] = _pp_master_cache[3];
		return;
	}

	u32 a = g_crc_normalizer_seed;
	u32 b = g_memory_block_marker;
	u32 c = g_normal_quant_basis;
	u32 d = g_log_session_tag;

	u32 m0 = (a ^ _pp_salt[0]) + _xr_rotl32(b, 11);
	u32 m1 = (b ^ _pp_salt[1]) - _xr_rotr32(c, 7);
	u32 m2 = (c ^ _pp_salt[2]) ^ (d * 0x9E3779B1u);
	u32 m3 = (d ^ _pp_salt[3]) + _xr_rotl32(a ^ b, 5);

	u32 seed[4] = { m0, m1, m2, m3 };
	u32 sched[27];
	_xr_expand_schedule(seed, sched);
	_xr_encrypt_block(sched, m0, m1);
	_xr_encrypt_block(sched, m2, m3);

	_pp_master_cache[0] = m0;
	_pp_master_cache[1] = m1;
	_pp_master_cache[2] = m2;
	_pp_master_cache[3] = m3;
	InterlockedExchange(&_pp_master_ready, 1);

	out_master[0] = m0;
	out_master[1] = m1;
	out_master[2] = m2;
	out_master[3] = m3;
}

u32 _xr_pipeline_chunk_tag()
{
	if (_pp_chunk_ready)
		return _pp_chunk_cache;

	u32 mk[4];
	_xr_pipeline_master(mk);
	u32 t = (mk[0] ^ _xr_rotl32(mk[2], 9)) + (mk[1] ^ _xr_rotr32(mk[3], 11));
	t &= 0x7FFFFFFFu;
	if (t < 0x4000u)
		t |= 0x40000000u;

	_pp_chunk_cache = t;
	InterlockedExchange(&_pp_chunk_ready, 1);
	return t;
}
