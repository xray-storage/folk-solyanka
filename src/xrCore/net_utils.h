#pragma once

#include "client_id.h"

const	u32			NET_PacketSizeLimit = (16 * 1024);
#define SMALL_BUFFER 1024 		// Для простых евентов обычно идеально !


template<typename T>
IC	void write_bits(const u32& bit_count, const u32& value, u32& current, T& output)
{
	output |= ((value & ((T(1) << bit_count) - 1)) << current);
	current += bit_count;
}

template<typename T>
IC	u32 read_bits(const u32& bit_count, u32& current, const u8& output)
{
	u32			result = (output >> current) & ((T(1) << bit_count) - 1);
	current += bit_count;
	return result;
}

struct XRCORE_API IIniFileStream
{
	virtual void	 __stdcall 	move_begin() = 0;

	virtual void	 __stdcall 	w_float(float a) = 0;
	virtual void 	 __stdcall 	w_vec3(const Fvector& a) = 0;
	virtual void 	 __stdcall 	w_vec4(const Fvector4& a) = 0;
	virtual void 	 __stdcall 	w_u64(u64 a) = 0;
	virtual void 	 __stdcall 	w_s64(s64 a) = 0;
	virtual void 	 __stdcall 	w_u32(u32 a) = 0;
	virtual void 	 __stdcall 	w_s32(s32 a) = 0;
	virtual void 	 __stdcall 	w_u16(u16 a) = 0;
	virtual void 	__stdcall	w_s16(s16 a) = 0;
	virtual void	__stdcall	w_u8(u8 a) = 0;
	virtual void	__stdcall	w_s8(s8 a) = 0;
	virtual void	__stdcall	w_stringZ(LPCSTR S) = 0;

	virtual void	__stdcall	r_vec3(Fvector&) = 0;
	virtual void	__stdcall	r_vec4(Fvector4&) = 0;
	virtual void	__stdcall	r_float(float&) = 0;
	virtual void	__stdcall	r_u8(u8&) = 0;
	virtual void	__stdcall	r_u16(u16&) = 0;
	virtual void	__stdcall	r_u32(u32&) = 0;
	virtual void	__stdcall	r_u64(u64&) = 0;
	virtual void	__stdcall	r_s8(s8&) = 0;
	virtual void	__stdcall	r_s16(s16&) = 0;
	virtual void	__stdcall	r_s32(s32&) = 0;
	virtual void	__stdcall	r_s64(s64&) = 0;

	virtual void	__stdcall	r_string(LPSTR dest, u32 dest_size) = 0;
	//	virtual void	__stdcall	r_tell			()							= 0;
	//	virtual void	__stdcall	r_seek			(u32 pos)					= 0;
	virtual void	__stdcall	skip_stringZ() = 0;
};


#define INI_W(what_to_do)\
if(inistream)\
{\
	inistream->what_to_do;\
}

#define INI_ASSERT(what_to_do)\
{\
if(inistream)\
	R_ASSERT3(0,#what_to_do,"not implemented");\
}


// Helper Quantize

extern int BITS_PER_COMPONENT;
uint32_t encode_coord(float v);
float decode_coord(uint32_t v);

struct XRCORE_API NET_Buffer
{
	BYTE	data_initialized[SMALL_BUFFER] = {0};
	BYTE*	data_buffer_cache = nullptr;
public:
 	u32		count = 0;
	u32		max_buffer_size = SMALL_BUFFER;
 
	void convert_to_big(size_t new_size);
	BYTE* get_data();
	void set_data(void* data, size_t size);

	NET_Buffer() = default;
	~NET_Buffer() { if (data_buffer_cache) xr_delete(data_buffer_cache); }
};
  
class XRCORE_API INET_PacketQuantized
{
public:

	virtual void w(const void* data, u32 count) {};
	virtual void r(void* data, u32 count)		{};

	// Прямая конвертация angle
	float cvt_q8_to_float(u8& val, float min, float max)
	{
		float A = (float(val) / 255.0001f) * (max - min) + min;	// floating-point-error possible
		return A;
	}

	float cvt_q16_to_float(u16& val, float min, float max)
	{
		float A = (float(val) * (max - min)) / 65535.f + min;		// floating-point-error possible
		return A;
	}

	u8 cvt_float_to_q8(float a, float min, float max)
	{
		float q = (a - min) / (max - min);
		return (u8(iFloor(q * 255.f + 0.5f)));
	};

	u16 cvt_float_to_q16(float a, float min, float max)
	{
		float q = (a - min) / (max - min);
		return (u16(iFloor(q * 65535.f + 0.5f)));
	};

	void w_bits_float_q8(float a, float min, float max)
	{
		w_bits(cvt_float_to_q8(a, min, max), 8);
	}

	void r_bits_float_q8(float& a, float min, float max)
	{
		u8 v; r_bits(v, 8);
		a = cvt_q8_to_float(v, min, max);
	}

	// BITS Writing 
private:
	u8		bit_buffer = 0;     // временный байт
	u8		bit_count = 0;      // сколько битов в bit_buffer уже записано

public:
	// запись одного бита
	void	w_bit(bool value)
	{
		// Установить бит в bit_buffer
		if (value)
			bit_buffer |= (1 << bit_count);

		bit_count++;

		// Если байт набрался — сбрасываем
		if (bit_count == 8)
		{
			w(&bit_buffer, 1);
			bit_buffer = 0;
			bit_count = 0;
		}
	}

	// запись нескольких битов (младшие биты вперёд)
	void	w_bits(u32 value, u32 count)
	{
		VERIFY(count <= 32);

		for (u32 i = 0; i < count; ++i)
		{
			bool bit = (value >> i) & 1;
			w_bit(bit);
		}
	}

	// сброс оставшихся битов (если нужно завершить пакет)
	void	w_bit_flush()
	{
		if (bit_count > 0)
		{
			w(&bit_buffer, 1);
			bit_buffer = 0;
			bit_count = 0;
		}
	}

	//Reading 
private:
	u8		read_bit_buffer = 0;   // текущий байт, из которого читаем биты
	u8		read_bit_count = 8;    // сколько битов уже прочитано (8 = нужно загрузить байт заново)

public:
	// чтение одного бита
	bool	r_bit()
	{
		// если все 8 битов прочитано — загружаем новый байт
		if (read_bit_count == 8)
		{
			r(&read_bit_buffer, 1);
			read_bit_count = 0;
		}

		bool bit = (read_bit_buffer >> read_bit_count) & 1;
		read_bit_count++;
		return bit;
	}

	// чтение нескольких битов (LSB-first)
	template<typename T>
	void		r_bits(T& value, u32 count)
	{
		value = 0;
		for (u32 i = 0; i < count; ++i)
		{
			if (r_bit())
				value |= (1 << i);
		}
	}

	template<typename T>
	T		r_bits(u32 count)
	{
		T value = 0;
		for (u32 i = 0; i < count; ++i)
		{
			if (r_bit())
				value |= (1 << i);
		}

		return value;
	}

	// заставит r_bit() загрузить следующий байт
	void r_bit_align()
	{
		read_bit_count = 8;
	}

	/** Quantized **/
	void w_vec3_angle_bits(const Fvector& vec)
	{
		w_bits_float_q8(vec.x, 0, PI_MUL_2);
		w_bits_float_q8(vec.y, 0, PI_MUL_2);
		w_bits_float_q8(vec.z, 0, PI_MUL_2);
	}

	void r_vec3_angle_bits(Fvector& vec)
	{
		r_bits_float_q8(vec.x, 0, PI_MUL_2);
		r_bits_float_q8(vec.y, 0, PI_MUL_2);
		r_bits_float_q8(vec.z, 0, PI_MUL_2);
	}

	void w_vec3_bits(const Fvector& vec)
	{
		uint32_t x = encode_coord(vec.x);
		uint32_t y = encode_coord(vec.y);
		uint32_t z = encode_coord(vec.z);

		w_bits(x, BITS_PER_COMPONENT);
		w_bits(y, BITS_PER_COMPONENT);
		w_bits(z, BITS_PER_COMPONENT);
	}

	void r_vec3_bits(Fvector& vec)
	{
		uint32_t x; r_bits(x, BITS_PER_COMPONENT);
		uint32_t y; r_bits(y, BITS_PER_COMPONENT);
		uint32_t z; r_bits(z, BITS_PER_COMPONENT);

		vec.x = decode_coord(x);
		vec.y = decode_coord(y);
		vec.z = decode_coord(z);
	}
};
 
class XRCORE_API NET_Packet : public INET_PacketQuantized
{
public:
	bool			w_allow;

	struct W_guard
	{
		bool* guarded;
		W_guard(bool* b) :guarded(b) { *b = true; }
		~W_guard() { *guarded = false; }
	};


	// Buffer Data 
public:
	u32				r_pos = 0;
	NET_Buffer				B;

	// Оператор передачи копии
	// NET_Packet& operator=(const NET_Packet& Other) = delete;
	
	NET_Packet() : inistream(NULL), w_allow(true), timeReceive(0)
	{
	}

	NET_Packet(size_t new_size) : inistream(NULL), w_allow(true), timeReceive(0)
	{
		B.convert_to_big(new_size);
	}

	virtual void construct(const void* data, unsigned size)
	{
		B.convert_to_big(size);

 		memcpy(B.get_data(), data, size);
		B.count = size;
	}
 
	virtual void _copy(NET_Packet& Other)
	{
		B.convert_to_big(Other.B.count);
 		memcpy(B.get_data(), Other.B.get_data(), Other.B.count);
		B.count = Other.B.count;
		r_pos   = Other.r_pos;
	}
	 
	virtual void _read_other(NET_Packet& Other, u32 size)
	{
		if (Other.B.count < Other.r_pos + size)
		{
			if (IsDebuggerPresent()) DebugBreak();
		}
		// R_ASSERT();

		B.convert_to_big(size);
		Other.r(B.get_data(), size);
		
		B.count = size;
		r_pos   = 0;
	}


	// BASE CALLS

	virtual void w(const void* data, u32 count)
	{
		B.convert_to_big(B.count + count);

		if (B.count + count > B.max_buffer_size)
			Msg("PacketWrite: %p | size: %u | buffer: %u size", this, B.count + count, B.max_buffer_size);

		CopyMemory(&B.get_data()[B.count], data, count);
		B.count += count;
	}

	virtual void r(void* data, u32 count)
	{
 		if (r_pos + count > B.max_buffer_size)
			Msg("PacketRead:  %p | size: %u | buffer: %u size", this, B.count + count, B.max_buffer_size);

		CopyMemory(data, &B.get_data()[r_pos], count);
		r_pos += count;
	}

	// Write - seek, tell, start
  	virtual void write_start()								 { B.count = 0;	INI_W(move_begin()); }
	virtual void w_begin(u16 type)							 { B.count = 0;	w_u16(type);		 }
 	virtual void w_seek(u32 pos, const void* p, u32 count)   { CopyMemory(&B.get_data()[pos], p, count); }
	virtual u32	 w_tell()									 { return B.count; }

	// read - seek, eof, tell
	virtual void read_start()								 { r_pos = 0; INI_W(move_begin()); }
 	virtual u32  r_begin(u16& type)							 { r_pos = 0;	if (!inistream)		r_u16(type); else inistream->r_u16(type); return timeReceive; } 
	virtual bool r_eof()									 { return			(r_pos >= B.count);	}
 	virtual u32  r_elapsed()								 { return			(B.count - r_pos);	}
 	virtual void r_advance(u32 size)						 { r_pos += size;	VERIFY(r_pos <= B.count); }
	virtual void r_seek(u32 pos)							 { r_pos = pos;	}
 	virtual u32  r_tell()									 { return r_pos;	}

public:
	IIniFileStream* inistream;

	u32				timeReceive;


	// writing - utilities
	virtual void w_float(float a)								{ W_guard g(&w_allow);  w(&a, 4);				INI_W(w_float(a)); }		// float
	virtual void w_u64(u64 a)									{ W_guard g(&w_allow);  w(&a, 8);				INI_W(w_u64(a)); }			// qword (8b)
	virtual void w_s64(s64 a)									{ W_guard g(&w_allow);  w(&a, 8);				INI_W(w_s64(a)); }			// qword (8b)
	virtual void w_u32(u32 a)									{ W_guard g(&w_allow);  w(&a, 4);				INI_W(w_u32(a)); }			// dword (4b)
	virtual void w_s32(s32 a)									{ W_guard g(&w_allow);  w(&a, 4);				INI_W(w_s32(a)); }			// dword (4b)
	virtual void w_u16(u16 a)									{ W_guard g(&w_allow);  w(&a, 2);				INI_W(w_u16(a)); }			// word (2b)
	virtual void w_s16(s16 a)									{ W_guard g(&w_allow);  w(&a, 2);				INI_W(w_s16(a)); }			// word (2b)
	virtual void w_u8(u8 a)										{ W_guard g(&w_allow);  w(&a, 1);				INI_W(w_u8(a)); }			// byte (1b)
	virtual void w_s8(s8 a)										{ W_guard g(&w_allow);  w(&a, 1);				INI_W(w_s8(a)); }			// byte (1b)
 
	// vectors - quantized
	virtual void w_float_q16(float a, float min, float max)	 	{ float q = (a - min) / (max - min); w_u16(u16(iFloor(q * 65535.f + 0.5f))); }
	virtual void w_float_q8(float a, float min, float max)	 	{ float q = (a - min) / (max - min);  w_u8(u8(iFloor(q * 255.f + 0.5f))); }
	virtual void w_vec3_angle(Fvector a)					 	{ w_angle8(a.x); w_angle8(a.y); w_angle8(a.z); }
 	virtual void w_angle16(float a)							 	{ w_float_q16(angle_normalize(a), 0, PI_MUL_2); }
	virtual void w_angle8(float a)							 	{ w_float_q8(angle_normalize(a), 0, PI_MUL_2); }
  	virtual void w_vec3(const Fvector& a)					 	{ W_guard g(&w_allow);  w(&a, 3 * sizeof(float)); INI_W(w_vec3(a)); }		// vec3
	virtual void w_vec4(const Fvector4& a)					 	{ W_guard g(&w_allow);  w(&a, 4 * sizeof(float)); INI_W(w_vec4(a)); }		// vec4
 	virtual void w_dir(const Fvector& D)					 	{ w_u16(pvCompress(D)); }
 	virtual void w_matrix(Fmatrix& M)						 	{ w_vec3(M.i); w_vec3(M.j); w_vec3(M.k); w_vec3(M.c); }
	
	// client-id
	virtual void w_clientID(ClientID& C)					 	{ w_u32(C.value()); }

	// Chunks saving !
 	virtual void w_chunk_open8(u32& position)				 	{ position = w_tell(); w_u8(0); INI_ASSERT(w_chunk_open8) }
 	virtual void w_chunk_close8(u32 position)				 	{ u32 size = u32(w_tell() - position) - sizeof(u8); u8	_size = (u8)size;	w_seek(position, &_size, sizeof(_size));INI_ASSERT(w_chunk_close8)	}
  	virtual void w_chunk_open16(u32& position)				 	{ position = w_tell();		w_u16(0);		INI_ASSERT(w_chunk_open16)	}
 	virtual void w_chunk_close16(u32 position)				 	{ u32 size = u32(w_tell() - position) - sizeof(u16); u16	_size = (u16)size;	w_seek(position, &_size, sizeof(_size)); INI_ASSERT(w_chunk_close16) }

	// reading - utilities
	virtual void r_vec3(Fvector& A)							 	{ if (!inistream)	r(&A, sizeof(Fvector)); 	else		inistream->r_vec3(A);	} // vec3
	virtual void r_vec4(Fvector4& A)						 	{ if (!inistream)	r(&A, sizeof(Fvector4));	else		inistream->r_vec4(A);	} // vec4
	virtual void r_float(float& A)							 	{ if (!inistream)	r(&A, sizeof(float));		else		inistream->r_float(A);	} // float
	virtual void r_u64(u64& A)								 	{ if (!inistream)	r(&A, sizeof(u64));			else		inistream->r_u64(A);	} // qword (8b)
	virtual void r_s64(s64& A)								 	{ if (!inistream)	r(&A, sizeof(s64));			else		inistream->r_s64(A);	} // qword (8b)
	virtual void r_u32(u32& A)								 	{ if (!inistream)	r(&A, sizeof(u32));			else		inistream->r_u32(A);	} // dword (4b)
	virtual void r_s32(s32& A)								 	{ if (!inistream)	r(&A, sizeof(s32));			else		inistream->r_s32(A);	} // dword (4b)
	virtual void r_u16(u16& A)								 	{ if (!inistream)	r(&A, sizeof(u16));			else		inistream->r_u16(A);	} // word (2b)
	virtual void r_s16(s16& A)								 	{ if (!inistream)	r(&A, sizeof(s16));			else		inistream->r_s16(A);	} // word (2b)
	virtual void r_u8(u8& A)								 	{ if (!inistream)	r(&A, sizeof(u8));			else		inistream->r_u8(A);		} // byte (1b)
 	virtual void r_s8(s8& A)								 	{ if (!inistream)	r(&A, sizeof(s8));			else		inistream->r_s8(A);		} // byte (1b)

	// IReader compatibility
	virtual float r_float_q8(float min, float max)		     	{ float		A;	r_float_q8(A, min, max);	return		A; }
	virtual float r_float_q16(float min, float max)		     	{ float		A;	r_float_q16(A, min, max);		return		A; }
  	virtual float r_float()								     	{ float		A;	r_float(A);	return		(A);}  // 4 byte
	virtual u64 r_u64()									     	{ u64 		A;	r_u64(A);	return		(A); } // qword (8b)
	virtual s64 r_s64()									     	{ s64 		A;	r_s64(A);	return		(A); } // qword (8b)
	virtual u32 r_u32()									     	{ u32 		A;	r_u32(A);	return		(A); } // dword (4b)
	virtual s32 r_s32()									     	{ s32		A;	r_s32(A);	return		(A); } // dword (4b)
	virtual u16 r_u16()									     	{ u16		A;	r_u16(A);	return		(A); } // word (2b)
	virtual s16 r_s16()									     	{ s16		A;	r_s16(A);	return		(A); } // word (2b)
	virtual u8 r_u8()									     	{ u8		A;	r_u8(A);	return		(A); } // byte (1b)
	virtual s8 r_s8()									     	{ s8		A;  r_s8(A);	return		(A); } // byte (1b)

	virtual void r_float_q16(float& A, float min, float max) 	{ u16	val; r_u16(val); A = (float(val) * (max - min)) / 65535.f + min; }  // floating-point-error possible
 	virtual void r_float_q8(float& A, float min, float max)	 	{ u8	val; r_u8(val); A = (float(val) / 255.0001f) * (max - min) + min; } // floating-point-error possible
 	virtual void r_angle16(float& A)						 	{ r_float_q16(A, 0, PI_MUL_2); }
 	virtual void r_angle8(float& A)							 	{ r_float_q8(A, 0, PI_MUL_2);	}
	virtual void r_dir(Fvector& A)							 	{ u16 t; r_u16(t); pvDecompress(A, t); }
 	virtual void r_matrix(Fmatrix& M)						 	{ r_vec3(M.i);	M._14_ = 0;	r_vec3(M.j);	M._24_ = 0;	r_vec3(M.k);	M._34_ = 0;	r_vec3(M.c);	M._44_ = 1;	}
 	virtual void r_clientID(ClientID& C)					 	{u32 tmp;r_u32(tmp); C.set(tmp); }

	// vectors
	virtual Fvector r_vec3()								 	{ Fvector	A;	r_vec3(A);	return		(A);	}
	virtual Fvector4 r_vec4()								 	{ Fvector4	A;	r_vec4(A);	return		(A);	}
	virtual Fvector r_vec3_angle()							 	{ Fvector value; r_angle8(value.x); r_angle8(value.y); r_angle8(value.z); return value; }
 	virtual void r_vec3_angle(Fvector& HPB)					 	{ r_angle8(HPB.x); r_angle8(HPB.y); r_angle8(HPB.z); }

	// w-r s-direction
	virtual void w_sdir  (const Fvector& D)
	{
		Fvector C;
		float mag = D.magnitude();
		if (mag > EPS_S) {
			C.div(D, mag);
		}
		else {
			C.set(0, 0, 1);
			mag = 0;
		}
		w_dir(C);
		w_float(mag);
	};

 	virtual void r_sdir(Fvector& A)   { u16 t; float	s;	r_u16(t); r_float(s); pvDecompress(A, t);		A.mul(s); }

	// Reading strings
 
	void r_stringZ_s(LPSTR string, u32 const size)
	{
		if (inistream)
		{
			inistream->r_string(string, size);
			return;
		}

		LPCSTR data = LPCSTR(B.get_data() + r_pos);
		u32 length = xr_strlen(data);
		R_ASSERT2((length + 1) <= size, "buffer overrun");
		r(string, length + 1);
	}
	void r_stringZ(LPSTR S)
	{
		if (!inistream) {
			LPCSTR	data = LPCSTR(&B.get_data()[r_pos]);
			size_t	len = xr_strlen(data);
			r(S, (u32)len + 1);
		}
		else {
			inistream->r_string(S, 4096);//???
		}
	}
 	void r_stringZ(xr_string& dest)
	{
		if (!inistream)
		{
			dest = LPCSTR(&B.get_data()[r_pos]);
			r_advance(u32(dest.size() + 1));
		}
		else
		{
			string4096		buff;
			inistream->r_string(buff, sizeof(buff));
			dest = buff;
		}
	}
 	void r_stringZ(shared_str& dest)
	{
		if (!inistream)
		{
			dest = LPCSTR(&B.get_data()[r_pos]);
			r_advance(dest.size() + 1);
		}
		else {
			string4096		buff;
			inistream->r_string(buff, sizeof(buff));
			dest = buff;
		}
	}

 	void skip_stringZ()
	{
		if (!inistream)
		{
			LPCSTR	data = LPCSTR(&B.get_data()[r_pos]);
			u32	len = xr_strlen(data);
			r_advance(len + 1);
		}
		else {
			inistream->skip_stringZ();
		}
	}


	// Writing - strings
	void w_stringZ(LPCSTR S)			{ W_guard g(&w_allow); w(S, (u32)xr_strlen(S) + 1); INI_W(w_stringZ(S)); }
	void w_stringZ(const shared_str& p)
	{
		W_guard g(&w_allow);
		if (*p)
		{
			w(*p, p.size() + 1);
		}
		else
		{
			IIniFileStream* tmp = inistream;
			inistream = NULL;
			w_u8(0);
			inistream = tmp; //hack -(
		}

		INI_W(w_stringZ(p.c_str()));
	}
};
