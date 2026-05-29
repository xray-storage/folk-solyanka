////////////////////////////////////////////////////////////////////////////
//	Module 		: pch_script.h
//	Created 	: 23.05.2007
//  Modified 	: 10.08.2007
//	Author		: Dmitriy Iassenev
//	Description : precompiled header for lua and luabind users
////////////////////////////////////////////////////////////////////////////

#pragma once 

#include "stdafx.h"

extern "C" {
	#include <lua/lua.h>
	#include <lua/lualib.h>
	#include <lua/lauxlib.h>
};

#pragma warning(disable:4995)
#include <luabind/luabind.hpp>
 

#include <luabind/object.hpp>
#include <luabind/functor.hpp>
#include <luabind/operator.hpp>
#include <luabind/adopt_policy.hpp>
#include <luabind/return_reference_to_policy.hpp>
#include <luabind/out_value_policy.hpp>
#include <luabind/iterator_policy.hpp>


struct SafeWrapBase : public luabind::wrap_base
{
public:
    template<typename R, typename... Args>
    R call_member_safe(char const* name, const Args&... args)
    {
        OPTICK_EVENT("LUA WRAPPER CALL");

        std::lock_guard lock(Device.lua_locks);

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

    SafeFunctor(const luabind::functor<T>& f) : impl(f)
    {
    }

    template<typename... Args>
    T operator()(Args&&... args) const
    {
        OPTICK_EVENT("LUA FUNCTOR CALL");

        // se7kills Возможно нужно будет рекурсия
        std::lock_guard lock(Device.lua_locks);

        if constexpr (std::is_same_v<T, void>)
        {
            impl(std::forward<Args>(args)...);  // ��� return
        }
        else
        {
            auto ret = impl(std::forward<Args>(args)...); // � return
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

