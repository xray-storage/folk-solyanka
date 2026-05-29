#pragma once

extern XRCORE_API u32 g_crc_normalizer_seed;
extern XRCORE_API u32 g_memory_block_marker;
extern XRCORE_API u32 g_normal_quant_basis;
extern XRCORE_API u32 g_log_session_tag;

XRCORE_API void _xr_pipeline_master(u32 out_master[4]);
XRCORE_API u32  _xr_pipeline_chunk_tag();

static __forceinline u32 _xr_rotl32(u32 x, int n)
{
	return (x << n) | (x >> (32 - n));
}

static __forceinline u32 _xr_rotr32(u32 x, int n)
{
	return (x >> n) | (x << (32 - n));
}

#define _XR_RND(X, Y, K) do { (X) = _xr_rotr32((X), 8); (X) += (Y); (X) ^= (K); (Y) = _xr_rotl32((Y), 3); (Y) ^= (X); } while (0)

static __forceinline void _xr_expand_schedule(const u32 key_in[4], u32 schedule[27])
{
	u32 a = key_in[0];
	u32 l0 = key_in[1];
	u32 l1 = key_in[2];
	u32 l2 = key_in[3];
	schedule[0] = a;
	for (u32 i = 0; i < 26; ++i)
	{
		u32* lptr = (i % 3 == 0) ? &l0 : ((i % 3 == 1) ? &l1 : &l2);
		_XR_RND(*lptr, a, i);
		schedule[i + 1] = a;
	}
}

static __forceinline void _xr_encrypt_block(const u32 schedule[27], u32& x, u32& y)
{
	for (u32 i = 0; i < 27; ++i)
		_XR_RND(x, y, schedule[i]);
}

static __forceinline void _xr_stream_xor(const u32 schedule[27], u64 nonce, u8* data, size_t len)
{
	u64 counter = 0;
	while (len)
	{
		u32 x = u32(nonce) ^ u32(counter);
		u32 y = u32(nonce >> 32) ^ u32((counter << 1) + 0x9E3779B1u);
		_xr_encrypt_block(schedule, x, y);
		u8 ks[8];
		ks[0] = u8(x); ks[1] = u8(x >> 8); ks[2] = u8(x >> 16); ks[3] = u8(x >> 24);
		ks[4] = u8(y); ks[5] = u8(y >> 8); ks[6] = u8(y >> 16); ks[7] = u8(y >> 24);
		size_t take = (len < 8) ? len : 8;
		for (size_t i = 0; i < take; ++i)
			data[i] ^= ks[i];
		data += take;
		len  -= take;
		++counter;
	}
}

static __forceinline void _xr_stream_xor_window(const u32 schedule[27], u64 nonce, u64 byte_offset, u8* data, size_t len)
{
	u64 counter = byte_offset / 8;
	u32 skip    = u32(byte_offset & 7);
	u8 ks[8];

	while (len)
	{
		u32 x = u32(nonce) ^ u32(counter);
		u32 y = u32(nonce >> 32) ^ u32((counter << 1) + 0x9E3779B1u);
		_xr_encrypt_block(schedule, x, y);
		ks[0] = u8(x); ks[1] = u8(x >> 8); ks[2] = u8(x >> 16); ks[3] = u8(x >> 24);
		ks[4] = u8(y); ks[5] = u8(y >> 8); ks[6] = u8(y >> 16); ks[7] = u8(y >> 24);

		size_t avail = 8 - skip;
		size_t take  = (len < avail) ? len : avail;
		for (size_t i = 0; i < take; ++i)
			data[i] ^= ks[skip + i];

		data += take;
		len  -= take;
		skip  = 0;
		++counter;
	}
}

static __forceinline void _xr_derive_file_key(const u32 master[4], u32 archive_id, u32 ptr_offset, u32 out_key[4])
{
	u32 a = master[0] ^ (archive_id * 0x9E3779B1u);
	u32 b = master[1] ^ _xr_rotl32(ptr_offset, 13) ^ 0x85EBCA77u;
	u32 c = master[2] ^ (ptr_offset * 0xC2B2AE3Du);
	u32 d = master[3] ^ _xr_rotl32(archive_id ^ ptr_offset, 7);
	u32 sched[27];
	_xr_expand_schedule(master, sched);
	_xr_encrypt_block(sched, a, b);
	_xr_encrypt_block(sched, c, d);
	out_key[0] = a; out_key[1] = b; out_key[2] = c; out_key[3] = d;
}

static __forceinline void _xr_derive_toc_key(const u32 master[4], u32 archive_id, u32 out_key[4])
{
	u32 a = master[0] ^ _xr_rotl32(archive_id, 1);
	u32 b = master[1] ^ _xr_rotr32(archive_id, 5);
	u32 c = master[2] ^ (archive_id * 0x27D4EB2Fu);
	u32 d = master[3] ^ (archive_id + 0x7C159E73u);
	u32 sched[27];
	_xr_expand_schedule(master, sched);
	_xr_encrypt_block(sched, a, b);
	_xr_encrypt_block(sched, c, d);
	out_key[0] = a; out_key[1] = b; out_key[2] = c; out_key[3] = d;
}

static __forceinline void _xr_mix_entry_fields(u32& crc, u32& size_real, u32& ptr, u32& size_compressed)
{
	size_real       ^= _xr_rotl32(crc, 11);
	ptr             ^= _xr_rotl32(size_real, 7);
	size_compressed ^= _xr_rotl32(ptr, 17);
}

static __forceinline void _xr_unmix_entry_fields(u32& crc, u32& size_real, u32& ptr, u32& size_compressed)
{
	size_compressed ^= _xr_rotl32(ptr, 17);
	ptr             ^= _xr_rotl32(size_real, 7);
	size_real       ^= _xr_rotl32(crc, 11);
}

static __forceinline u32 _xr_archive_id_of(const char* full_path)
{
	const char* base = full_path;
	for (const char* p = full_path; *p; ++p)
	{
		if (*p == '\\' || *p == '/') base = p + 1;
	}
	u32 h = 0x811C9DC5u;
	for (const char* p = base; *p; ++p)
	{
		char c = *p;
		if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
		h ^= u8(c);
		h *= 0x01000193u;
	}
	return h;
}
