#pragma once

#pragma pack(push, 4)
//////////////////////////////////////////////////////////////////////////
typedef const char* str_c;

//////////////////////////////////////////////////////////////////////////
#pragma warning(disable : 4200)
struct		XRCORE_API	str_value
{
	std::atomic<u32>					dwReference;
	u32					dwLength;
	str_value*			next;
	u32					dwCRC;
	char				value[];
};

struct		XRCORE_API	str_value_cmp { // less
	IC bool		operator ()	(const str_value* A, const str_value* B) const { return A->dwCRC < B->dwCRC; };
};

struct		XRCORE_API	str_hash_function {
	IC u32		operator ()	(str_value const* const value) const { return value->dwCRC; };
};

#pragma warning(default : 4200)

struct str_container_impl;
class IWriter;
//////////////////////////////////////////////////////////////////////////
class		XRCORE_API	str_container
{
private:
	str_container_impl* impl;

public:
	str_container();
	~str_container();

	str_value* dock(str_c value);
	void				clean();
	u32					stat_economy();
};
XRCORE_API	extern		str_container* g_pStringContainer;

//////////////////////////////////////////////////////////////////////////
class shared_str {
private:
	str_value* p_ = nullptr;

protected:
	void _dec() { if (0 == p_) return;	p_->dwReference--; 	if (0 == p_->dwReference)	p_ = 0; }
public:
	void _set(str_c rhs) { str_value* v = g_pStringContainer->dock(rhs); if (0 != v) v->dwReference++; _dec(); p_ = v; }
	void _set(shared_str const& rhs) { str_value* v = rhs.p_; if (0 != v) v->dwReference++; _dec(); p_ = v; }

	const str_value* _get() const { return p_; }

	// construction
	shared_str() = default;
	shared_str(str_c rhs) { _set(rhs); }
	shared_str(shared_str const& rhs) { _set(rhs); }
	~shared_str() { _dec(); }

	// assignment & accessors
	shared_str& operator=(str_c rhs) { _set(rhs); return *this; }
	shared_str& operator=(shared_str const& rhs) { _set(rhs); return *this; }

	str_c operator*() const { return p_ ? p_->value : nullptr; }
	bool operator!() const { return p_ == nullptr; }
	char operator[](size_t id) const { return p_->value[id]; }
	str_c c_str() const { return p_ ? p_->value : nullptr; }

	// misc
	u32 size() const { return p_ ? p_->dwLength : 0; }
	void swap(shared_str& rhs) { std::swap(p_, rhs.p_); }
	bool equal(const shared_str& rhs) const { return p_ == rhs.p_; }

	shared_str& printf(const char* format, ...);
};


// res_ptr == res_ptr
// res_ptr != res_ptr
// const res_ptr == ptr
// const res_ptr != ptr
// ptr == const res_ptr
// ptr != const res_ptr
// res_ptr < res_ptr
// res_ptr > res_ptr
IC bool operator	==	(shared_str const& a, shared_str const& b) { return a._get() == b._get(); }
IC bool operator	!=	(shared_str const& a, shared_str const& b) { return a._get() != b._get(); }
IC bool operator	<	(shared_str const& a, shared_str const& b) { return a._get() < b._get(); }
IC bool operator	>	(shared_str const& a, shared_str const& b) { return a._get() > b._get(); }

// externally visible standart functionality
IC void swap(shared_str& lhs, shared_str& rhs) { lhs.swap(rhs); }
IC u32	xr_strlen(shared_str& a) { return a.size(); }
IC int	xr_strcmp(const shared_str& a, const char* b) { return xr_strcmp(*a, b); }
IC int	xr_strcmp(const char* a, const shared_str& b) { return xr_strcmp(a, *b); }
IC int	xr_strcmp(const shared_str& a, const shared_str& b) { if (a.equal(b)) { return 0; } else { return xr_strcmp(*a, *b); } }
IC void	xr_strlwr(shared_str& src) { if (*src) { LPSTR lp = xr_strdup(*src); xr_strlwr(lp); src = lp; xr_free(lp); } }
#pragma pack(pop)