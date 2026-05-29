#include "stdafx.h"
#include "NET_utils.h"

// Для расширения кусок
#define RESIZE_SIZE  2 * 1024

// Квантование в 24 bits
constexpr float MIN_POS = -8192.0f;
constexpr float MAX_POS = 8192.0f;
constexpr float RANGE	= MAX_POS - MIN_POS;

// 24 бита на координату = 72 бита (9 байт с запасом) (Точность 0.001f)
extern int BITS_PER_COMPONENT = 24;
uint32_t MAX_INT_VALUE = (1u << BITS_PER_COMPONENT) - 1u;

// Сдвиг точности 0.002f
uint32_t encode_coord(float v)
{
	v = std::clamp(v, MIN_POS, MAX_POS);
	float norm = (v - MIN_POS) / RANGE;         // [0..1]
	return static_cast<uint32_t>(norm * MAX_INT_VALUE + 0.5f);
}

float decode_coord(uint32_t v)
{
	float norm = static_cast<float>(v) / static_cast<float>(MAX_INT_VALUE);
	return MIN_POS + norm * RANGE;
}

void NET_Buffer::convert_to_big(size_t new_size)
{
	if (new_size > max_buffer_size)
	{
		// Debug.LogStackTrace("Resize netpacket: ");
		// Msg("Resize Packet[%p]: %u", this, new_size);

		u32 resize_need = 0;
		while (new_size > resize_need)
			resize_need += RESIZE_SIZE;

		BYTE* data_new = xr_alloc<BYTE>(resize_need);
		if (data_buffer_cache)
		{
			CopyMemory(data_new, data_buffer_cache, count);
			xr_delete(data_buffer_cache);
		}
		else
		{
			CopyMemory(data_new, data_initialized, count);
		}

		data_buffer_cache = data_new;
		max_buffer_size = resize_need;
	}
}

BYTE* NET_Buffer::get_data( )
{
 	if (data_buffer_cache == nullptr)
	{
		return data_initialized;
	}
	else
	{
		return data_buffer_cache;
	}
}

void NET_Buffer::set_data(void* data, size_t size)
{
	convert_to_big(size);
	CopyMemory(get_data(), data, size);
}