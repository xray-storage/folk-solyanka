////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_script_space.h
//	Created 	: 22.09.2003
//  Modified 	: 22.09.2003
//	Author		: Dmitriy Iassenev
//	Description : XRay Script space
////////////////////////////////////////////////////////////////////////////

#pragma once

// Lua
#pragma warning(disable:4244)
#pragma warning(disable:4995)
#pragma warning(disable:4530)
#pragma warning(disable:4267)

//#define LUABIND_NO_EXCEPTIONS

extern "C" {
	//#define BOOST_NO_TEMPLATE_PARTIAL_SPECIALIZATION

	#include <lua/lua.h>
	#include <lua/lualib.h>
	#include <lua/lauxlib.h>
//	#include <lua/luajit.h>
}

// Lua-bind
#include <luabind/luabind.hpp>
#include <luabind/object.hpp>
#include <luabind/functor.hpp>
#include <luabind/operator.hpp>
#include <luabind/adopt_policy.hpp>
#include <luabind/return_reference_to_policy.hpp>
#include <luabind/out_value_policy.hpp>
#include <luabind/iterator_policy.hpp>


#pragma warning(default:4244)
#pragma warning(default:4995)
#pragma warning(default:4267)

typedef lua_State CLuaVirtualMachine;

struct SafeWrapBase : public luabind::wrap_base
{
public:
    template<typename R, typename... Args>
    R call_member_safe(char const* name, const Args&... args)
    {
        std::lock_guard lock(Device.lua_locks);
        
        OPTICK_EVENT("LUA MEMBER CALL");
        if constexpr (std::is_same_v<R, void>)
        {
            this->call<R>(name, args...);  // return
        }
        else
        {
            auto ret = this->call<R>(name, args...); // return
            return ret;
        }
    }

    template<typename R, typename... Args>
    R call_member_safe(char const* name, const Args&... args) const
    {
        std::lock_guard lock(Device.lua_locks);

        OPTICK_EVENT("LUA MEMBER CALL");
        if constexpr (std::is_same_v<R, void>)
        {
            this->call<R>(name, args...);  // return
        }
        else
        {
            auto ret = this->call<R>(name, args...); // return
            return ret;
        }
     }
};

template<typename T>
class SafeFunctor
{
public:
    mutable luabind::functor<T> impl;

    // Делай доступ к мьютексу по твоим требованиям (локальный, глобальный и т.д.)
    SafeFunctor() = default;

    // Проксируй операторы присваивания и т.д.
    SafeFunctor& operator=(const luabind::functor<T>& f)
    {
        impl = f;
        return *this;
    }

    SafeFunctor(const luabind::functor<T>& f)  : impl(f)
    {
    }
 
    template<typename... Args>
    T operator()(Args&&... args) const
    {
        // se7kills Возможно нужно будет рекурсия
        std::lock_guard lock(Device.lua_locks);

        OPTICK_EVENT("LUA FUNCTOR");
        if constexpr (std::is_same_v<T, void>)
        {
            impl(std::forward<Args>(args)...);  // ��� return
        }
        else
        {
            auto ret =  impl(std::forward<Args>(args)...); // � return
            return ret;
        }
    }

    bool is_valid() const
    {
        return impl.is_valid();
    }

    explicit operator bool() const {
        return static_cast<bool>(impl);
    }

    // Для совместимости — например, если нужно получить оригинальный functor
    operator luabind::functor<T>& () { return impl; }
    operator const luabind::functor<T>& () const { return impl; }
};

// FUNCTOR
struct SMemberCallback
{
	luabind::functor<void>	*m_lua_function;
	luabind::object			*m_lua_object;
	shared_str				m_method_name;
};

#include "ai_script_lua_space.h"
