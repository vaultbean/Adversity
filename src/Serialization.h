#pragma once
#include <SKSE/SKSE.h>
#include "Util.h"

namespace Adversity::Serialization
{
	template <typename T>
	struct IsVector : std::false_type
	{};
	template <typename... P>
	struct IsVector<std::vector<P...>> : std::true_type
	{};

	template <typename T>
	inline T Read(SKSE::SerializationInterface* serde)
	{
		T val;
		serde->ReadRecordData(&val, sizeof(val));
		return val;
	}

	template <>
	inline std::string Read<std::string>(SKSE::SerializationInterface* serde)
	{
		std::size_t nameSize;
		serde->ReadRecordData(&nameSize, sizeof(nameSize));

		std::string name;
		name.reserve(nameSize);

		char c;
		for (int i = 0; i < nameSize; i++) {
			serde->ReadRecordData(&c, sizeof(c));
			name += c;
		}
		return name;
	}

	template <>
	inline RE::TESForm* Read<RE::TESForm*>(SKSE::SerializationInterface* serde)
	{
		return Util::GetFormFromString(Read<std::string>(serde));
	}

	template <class T>
	inline void Read(SKSE::SerializationInterface* serde, std::vector<T>& a_values)
	{
		auto size = Read<std::size_t>(serde);
		for (; size > 0; size--) {
			a_values.push_back(Read<T>(serde));
		}
	}
	
	template <class T>
		requires IsVector<T>::value
	inline T Read(SKSE::SerializationInterface* serde)
	{
		T values;
		Read(serde, values);
		return values;
	}


	template <typename T>
	inline void Write(SKSE::SerializationInterface* serde, const T& value)
	{
		serde->WriteRecordData(&value, sizeof(value));
	}

	inline void Write(SKSE::SerializationInterface* serde, const std::string& name)
	{
		const auto& size = name.size();
		serde->WriteRecordData(&size, sizeof(size));

		char c;
		for (int i = 0; i < size; i++) {
			c = name[i];
			serde->WriteRecordData(&c, sizeof(c));
		}
	}

	template <typename T>
	inline void Write(SKSE::SerializationInterface* serde, const std::vector<T>& a_values)
	{
		const auto& size = a_values.size();
		serde->WriteRecordData(&size, sizeof(size));

		for (const auto& value : a_values) {
			// No explicit <T>: that would skip the std::string overload and dump the raw object bytes.
			Write(serde, value);
		}
	}

	inline void Write(SKSE::SerializationInterface* serde, RE::TESForm* a_form)
	{
		Write(serde, Util::GetFormIDString(a_form));
	}
}