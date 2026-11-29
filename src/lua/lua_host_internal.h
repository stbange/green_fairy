#ifndef GF_LUA_HOST_INTERNAL_H
#define GF_LUA_HOST_INTERNAL_H

#include "lua/lua_host.h"
#include <lauxlib.h>

#define GF_LUA_HOST_REG_KEY "gf_lua_host_ptr"

static inline GFLuaHost *gf_lua_get_host(lua_State *L) {
    lua_getfield(L, LUA_REGISTRYINDEX, GF_LUA_HOST_REG_KEY);
    GFLuaHost *h = (GFLuaHost *)lua_touserdata(L, -1);
    lua_pop(L, 1);
    return h;
}

/* Registers Pro DJ/Sound-Designer Lua bindings into the `gf` table on top of stack */
void gf_lua_register_pro_libs(lua_State *L);

/* Appends extended master meter/clock/pro fields into telemetry table on top of stack */
void gf_lua_push_pro_telemetry(lua_State *L, const GFAudioTelemetry *tel);

#endif
