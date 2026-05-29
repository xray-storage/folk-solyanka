#pragma once
#include <atomic>
#include <string_view>
#include "shared_string.h"

#pragma warning(disable: 4995)
// string(char)
class xr_string : public std::basic_string<char, std::char_traits<char>, xalloc<char> >
{
public:
	xr_string() {}
	xr_string(const std::basic_string<char, std::char_traits<char>, xalloc<char> >& right) { assign(right); }
	xr_string(const xr_string& right) { assign(right); }
	xr_string(xr_string&& right) { assign(right); }
	xr_string(const char* name) { assign(name); }
	xr_string(int a) { assign(std::to_string(a).c_str()); }
	inline xr_string& operator = (const std::basic_string<char, std::char_traits<char>, xalloc<char> >& right) { assign(right); return *this; }
	inline xr_string& operator = (const xr_string& right) { assign(right); return *this; }
	inline xr_string& operator = (xr_string&& right) { swap(right); return *this; }
	inline xr_string& sprintf(const char* format, ...)
	{
		string4096 	buf;
		va_list		p;
		va_start(p, format);
		int vs_sz = _vsnprintf(buf, sizeof(buf) - 1, format, p); buf[sizeof(buf) - 1] = 0;
		va_end(p);
		if (vs_sz)	assign(buf);
		return 		*this;
	}


	xr_string RemoveWhitespaces() const
	{
		size_t Size = size();
		if (Size == 0) return xr_string();

		xr_string Result;
		Result.reserve(Size);

		const char* OrigStr = data();

		for (size_t i = 0; i < Size; ++i)
		{
			if (OrigStr[i] != ' ')
			{
				Result.push_back(OrigStr[i]);
			}
		}

		return Result;
	}

};

using SStringVec = xr_vector<xr_string>;
using SStringVecIt = SStringVec::iterator;

namespace std
{
	template<>
	class hash<xr_string>
	{
	public:
		using is_transparent = void;
		using hash_type = std::hash<std::string_view>;
	public:
		size_t operator()(const xr_string& s) const
		{
			return hash_type{}(s);
		}

		size_t operator()(std::string_view s) const
		{
			return hash_type{}(s);
		}
	};
}

IC void	xr_strlwr(xr_string& src) { for (xr_string::iterator it = src.begin(); it != src.end(); it++) *it = xr_string::value_type(tolower(*it)); }

// FX: Hash str container
// Support: xr_string and shared_str
template<typename Key, typename Value>
using xr_string_map = std::unordered_map<Key, Value, std::hash<Key>, std::equal_to<>>;
