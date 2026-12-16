#pragma once

#include <new>
void* operator new[](size_t size, const char* pName, int flags, unsigned debugFlags, const char* file, int line);
void* operator new[](size_t size, size_t alignment, size_t alignmentOffset, const char* pName, int flags,
	unsigned debugFlags, const char* file, int line);

#pragma warning(push)
#if defined(FALLOUT4)
#	include "F4SE/F4SE.h"
#	include "RE/Fallout.h"
#	define SKSE F4SE
#	define SKSEAPI F4SEAPI
#	define SKSEPlugin_Load F4SEPlugin_Load
#	define SKSEPlugin_Query F4SEPlugin_Query
#else
#	include "RE/Skyrim.h"
#	include "SKSE/SKSE.h"
#endif

#pragma warning(pop)

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

using namespace std::literals;

namespace stl
{
	using namespace SKSE::stl;

	template <class T>
	void write_thunk_call(std::uintptr_t a_src)
	{
		SKSE::AllocTrampoline(14);
		auto& trampoline = SKSE::GetTrampoline();
		T::func = trampoline.write_call<5>(a_src, T::thunk);
	}

	template <class T>
	void write_thunk_call_6(std::uintptr_t a_src)
	{
		SKSE::AllocTrampoline(14);
		auto& trampoline = SKSE::GetTrampoline();
		T::func = *(uintptr_t*)trampoline.write_call<6>(a_src, T::thunk);
	}

	template <class F, size_t index, class T>
	void write_vfunc()
	{
		REL::Relocation<std::uintptr_t> vtbl{ F::VTABLE[index] };
		T::func = vtbl.write_vfunc(T::size, T::thunk);
	}

	template <std::size_t idx, class T>
	void write_vfunc(REL::VariantID id)
	{
		REL::Relocation<std::uintptr_t> vtbl{ id };
		T::func = vtbl.write_vfunc(idx, T::thunk);
	}

	template <class T>
	void write_thunk_jmp(std::uintptr_t a_src)
	{
		SKSE::AllocTrampoline(14);
		auto& trampoline = SKSE::GetTrampoline();
		T::func = trampoline.write_branch<5>(a_src, T::thunk);
	}

	template <class F, class T>
	void write_vfunc()
	{
		write_vfunc<F, 0, T>();
	}
}

namespace logger = SKSE::log;

namespace util
{
	using SKSE::stl::report_and_fail;
}

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <map>
#include <mutex>
#include <queue>
#include <random>
#include <ranges>
#include <regex>
#include <set>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <magic_enum.hpp>

using uint = uint32_t;

namespace fs = std::filesystem;

namespace Adversity::Papyrus
{

#define CONTEXTCONFIG(name, type)                                                                                           \
	inline type GetContext##name(RE::StaticFunctionTag*, std::string a_id, std::string a_key, type a_default, bool a_persist) \
	{                                                                                                                       \
		return Contexts::GetValue<type>(a_id, a_key, a_default, a_persist);                                                 \
	}                                                                                                                       \
	inline bool SetContext##name(RE::StaticFunctionTag*, std::string a_id, std::string a_key, type a_val, bool a_persist)     \
	{                                                                                                                       \
		return Contexts::SetValue<type>(a_id, a_key, a_val, a_persist);                                                     \
	} \


#define EVENTCONFIG(name, type)                                                                                                              \
	inline type GetEvent##name(RE::StaticFunctionTag*, std::string a_id, std::string a_key, type a_default, bool a_persist)             \
	{                                                                                                                               \
		return Events::GetValue<type>(a_id, a_key, a_default, a_persist);                                                                     \
	}                                                                                                                                            \
	inline bool SetEvent##name(RE::StaticFunctionTag*, std::string a_id, std::string a_key, type a_val, bool a_persist) \
	{                                                                                                                                            \
		return Events::SetValue<type>(a_id, a_key, a_val, a_persist);                                                              \
	} \

#define ACTORCONFIG(name, type)                                                                                                 \
	inline type GetActor##name(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor, std::string a_key, type a_default, bool a_persist) \
	{ \
		return Actors::GetValue<type>(a_context, a_actor, a_key, a_default, a_persist); \
	} \
	inline bool SetActor##name(RE::StaticFunctionTag*, std::string a_context, RE::Actor* a_actor, std::string a_key, type a_val, bool a_persist) \
	{ \
		return Actors::SetValue<type>(a_context, a_actor, a_key, a_val, a_persist); \
	} \

	

#define CONFIGFUNCS(configType)\
	configType(Bool, bool)\
	configType(Int, int) \
	configType(Float, float) \
	configType(String, std::string) \
	configType(Form, RE::TESForm*) \
	configType(BoolList, std::vector<bool>)         \
	configType(IntList, std::vector<int>)\
	configType(FloatList, std::vector<float>)         \
	configType(StringList, std::vector<std::string>)\
	configType(FormList, std::vector<RE::TESForm*>)\

	
#define REGISTERCONFIG(configType)           \
	configType(Bool)                         \
		configType(Int)                      \
			configType(Float)                \
				configType(String)           \
					configType(Form)         \
						configType(BoolList)     \
						configType(IntList)     \
						configType(FloatList)     \
						configType(StringList) \
							configType(FormList)\

#define REGISTERCONTEXT(name)      \
	REGISTERFUNC(GetContext##name) \
	REGISTERFUNC(SetContext##name)\

#define REGISTEREVENT(name)      \
		REGISTERFUNC(GetEvent##name) \
			REGISTERFUNC(SetEvent##name)\


#define REGISTERACTOR(name) \
						REGISTERFUNCND(GetActor##name)                                 \
							REGISTERFUNC(SetActor##name)





#define REGISTERFUNC(func) a_vm->RegisterFunction(#func##sv, "Adversity", func);
#define REGISTERFUNCND(func) a_vm->RegisterFunction(#func##sv, "Adversity", func, true);


	using VM = RE::BSScript::IVirtualMachine;
	using StackID = RE::VMStackID;
}

