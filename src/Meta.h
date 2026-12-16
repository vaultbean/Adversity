#pragma once

#include "Util.h"
#include "Serialization.h"

namespace Adversity
{
	// Forms are stored by FormID, never by raw pointer. Temporary references (e.g. NPCs picked
	// via crosshair) are freed when their cell unloads, and every form pointer is invalid after
	// loading a different save. A stored TESForm* would dangle and crash the VM when packed back
	// into Papyrus; a FormID is re-resolved on every read and comes back as None if it is gone.
	struct FormRef
	{
		RE::FormID id{ 0 };

		static FormRef From(const RE::TESForm* a_form) { return { a_form ? a_form->GetFormID() : 0 }; }
		RE::TESForm* Get() const { return id ? RE::TESForm::LookupByID(id) : nullptr; }
	};

	using GenericData = std::variant<
		std::monostate,
		bool,
		int,
		float,
		std::string,
		FormRef,
		std::vector<bool>,
		std::vector<int>,
		std::vector<float>,
		std::vector<std::string>,
		std::vector<FormRef>>;

	enum DataType
	{
		None,
		Bool,
		Int,
		Float,
		String,
		Form,
		BoolList,
		IntList,
		FloatList,
		StringList,
		FormList
	};

	class Meta
	{
		// Public API speaks TESForm*; storage uses FormRef.
		template <typename T>
		struct Stored
		{
			using type = T;
		};
		template <>
		struct Stored<RE::TESForm*>
		{
			using type = FormRef;
		};
		template <>
		struct Stored<std::vector<RE::TESForm*>>
		{
			using type = std::vector<FormRef>;
		};

		template <typename T>
		static const T& ToStored(const T& a_value) { return a_value; }
		static FormRef ToStored(RE::TESForm* a_form) { return FormRef::From(a_form); }
		static std::vector<FormRef> ToStored(const std::vector<RE::TESForm*>& a_forms)
		{
			std::vector<FormRef> refs;
			refs.reserve(a_forms.size());
			for (const auto form : a_forms) {
				refs.push_back(FormRef::From(form));
			}
			return refs;
		}

		template <typename T>
		static const T& FromStored(const T& a_value) { return a_value; }
		static RE::TESForm* FromStored(const FormRef& a_ref) { return a_ref.Get(); }
		static std::vector<RE::TESForm*> FromStored(const std::vector<FormRef>& a_refs)
		{
			std::vector<RE::TESForm*> forms;
			forms.reserve(a_refs.size());
			for (const auto& ref : a_refs) {
				forms.push_back(ref.Get());
			}
			return forms;
		}

		static FormRef ReadFormRef(SKSE::SerializationInterface* a_intfc)
		{
			const auto oldId = Serialization::Read<RE::FormID>(a_intfc);
			RE::FormID newId = 0;
			if (oldId && a_intfc->ResolveFormID(oldId, newId)) {
				return { newId };
			}
			return {};
		}

	public:
		Meta() = default;
		Meta(SKSE::SerializationInterface* a_intfc)
		{
			auto i = Serialization::Read<std::size_t>(a_intfc);
			_data.reserve(i);
			for (; i > 0; i--) {
				const auto key = Serialization::Read<std::string>(a_intfc);
				const auto index = Serialization::Read<std::size_t>(a_intfc);

				GenericData value;

				switch (index) {
					case DataType::None:
						break;
					case DataType::Bool:
						value = Serialization::Read<bool>(a_intfc);
						break;
					case DataType::Int:
						value = Serialization::Read<int>(a_intfc);
						break;
					case DataType::Float:
						value = Serialization::Read<float>(a_intfc);
						break;
					case DataType::String:
						value = Serialization::Read<std::string>(a_intfc);
						break;
					case DataType::Form:
						value = ReadFormRef(a_intfc);
						break;
					case DataType::BoolList:
						value = Serialization::Read<std::vector<bool>>(a_intfc);
						break;
					case DataType::IntList:
						value = Serialization::Read<std::vector<int>>(a_intfc);
						break;
					case DataType::FloatList:
						value = Serialization::Read<std::vector<float>>(a_intfc);
						break;
					case DataType::StringList:
						value = Serialization::Read<std::vector<std::string>>(a_intfc);
						break;
					case DataType::FormList:
					{
						std::vector<FormRef> refs;
						auto size = Serialization::Read<std::size_t>(a_intfc);
						refs.reserve(size);
						for (; size > 0; size--) {
							refs.push_back(ReadFormRef(a_intfc));
						}
						value = std::move(refs);
						break;
					}
					default:
						// Unknown layout: the rest of the record can't be parsed safely.
						logger::error("unrecognized type {} for key {}, discarding remaining data", index, key);
						return;
				}

				_data[key] = std::move(value);
			}
		}

		inline void Serialize(SKSE::SerializationInterface* a_intfc) const
		{
			Serialization::Write(a_intfc, _data.size());
			for (const auto& [key, value] : _data) {
				Serialization::Write(a_intfc, key);
				Serialization::Write(a_intfc, value.index());

				switch (value.index()) {
					case DataType::None:
						break;
					case DataType::Bool:
						Serialization::Write(a_intfc, std::get<bool>(value));
						break;
					case DataType::Int:
						Serialization::Write(a_intfc, std::get<int>(value));
						break;
					case DataType::Float:
						Serialization::Write(a_intfc, std::get<float>(value));
						break;
					case DataType::String:
						Serialization::Write(a_intfc, std::get<std::string>(value));
						break;
					case DataType::Form:
						Serialization::Write(a_intfc, std::get<FormRef>(value).id);
						break;
					case DataType::BoolList:
						Serialization::Write(a_intfc, std::get<std::vector<bool>>(value));
						break;
					case DataType::IntList:
						Serialization::Write(a_intfc, std::get<std::vector<int>>(value));
						break;
					case DataType::FloatList:
						Serialization::Write(a_intfc, std::get<std::vector<float>>(value));
						break;
					case DataType::StringList:
						Serialization::Write(a_intfc, std::get<std::vector<std::string>>(value));
						break;
					case DataType::FormList:
					{
						const auto& refs = std::get<std::vector<FormRef>>(value);
						Serialization::Write(a_intfc, refs.size());
						for (const auto& ref : refs) {
							Serialization::Write(a_intfc, ref.id);
						}
						break;
					}
				}
			}
		}

		// a bad value loses only its key
		inline void Read(const YAML::Node& a_node)
		{
			if (!a_node || !a_node.IsMap())
				return;
			for (YAML::const_iterator it = a_node.begin(); it != a_node.end(); ++it) {
				std::string key;
				try {
					key = Util::Lower(it->first.as<std::string>());
					if (it->second.IsSequence()) {
						_data[key] = ParseData(Load::List<std::string>(it->second, key));
					} else if (it->second.IsMap()) {
						logger::warn("{}: ignored {}, a map can't be a value", Load::Where(), key);
					} else {
						_data[key] = ParseData(it->second.as<std::string>(""));
					}
				} catch (const std::exception& e) {
					logger::warn("{}: ignored {}: {}", Load::Where(), key.empty() ? "a key" : key, e.what());
				}
			}
		}

		inline YAML::Node Write() const
		{
			YAML::Node node;

			for (const auto& [key, value] : _data) {
				switch (value.index()) {
					case DataType::None:
						node[key] = "";
						break;
					case DataType::Bool:
						node[key] = std::get<bool>(value);
						break;
					case DataType::Int:
						node[key] = std::get<int>(value);
						break;
					case DataType::Float:
						node[key] = std::get<float>(value);
						break;
					case DataType::String:
						node[key] = std::get<std::string>(value);
						break;
					case DataType::Form:
						node[key] = FormToString(std::get<FormRef>(value));
						break;
					case DataType::BoolList:
						node[key] = std::get<std::vector<bool>>(value);
						break;
					case DataType::IntList:
						node[key] = std::get<std::vector<int>>(value);
						break;
					case DataType::FloatList:
						node[key] = std::get<std::vector<float>>(value);
						break;
					case DataType::StringList:
						node[key] = std::get<std::vector<std::string>>(value);
						break;
					case DataType::FormList:
					{
						std::vector<std::string> values;
						for (const auto& ref : std::get<std::vector<FormRef>>(value)) {
							values.push_back(FormToString(ref));
						}
						node[key] = values;
						break;
					}
				}
			}

			return node;
		}

		// Numbers count as either int or float: YAML's "2" is an int and "2.0" a float, and Papyrus may write either, so a reader
		// asking for the other one still gets the value (a float read as an int is rounded)
		template <typename T>
		inline bool HasValue(const std::string& a_key) const
		{
			const auto iter = _data.find(Util::Lower(a_key));
			return iter != _data.end() && Convert<typename Stored<T>::type>(iter->second).has_value();
		}

		template <typename T>
		inline T GetValue(const std::string& a_key, T a_default) const
		{
			using S = typename Stored<T>::type;

			const auto iter = _data.find(Util::Lower(a_key));
			if (iter == _data.end()) {
				return a_default;
			}

			const auto value = Convert<S>(iter->second);
			return value ? FromStored(*value) : a_default;
		}

		template <typename T>
		inline void SetValue(const std::string& a_key, T a_value)
		{
			using S = typename Stored<T>::type;
			_data[Util::Lower(a_key)] = GenericData{ std::in_place_type<S>, ToStored(a_value) };
		}

	private:
		template <typename S>
		static std::optional<S> Convert(const GenericData& a_data)
		{
			if (const auto value = std::get_if<S>(&a_data)) {
				return *value;
			}
			if constexpr (std::is_same_v<S, float>) {
				if (const auto value = std::get_if<int>(&a_data)) {
					return static_cast<float>(*value);
				}
			} else if constexpr (std::is_same_v<S, int>) {
				if (const auto value = std::get_if<float>(&a_data)) {
					return static_cast<int>(std::lround(*value));
				}
			} else if constexpr (std::is_same_v<S, std::vector<float>>) {
				if (const auto values = std::get_if<std::vector<int>>(&a_data)) {
					S converted;
					for (const auto value : *values) {
						converted.push_back(static_cast<float>(value));
					}
					return converted;
				}
			} else if constexpr (std::is_same_v<S, std::vector<int>>) {
				if (const auto values = std::get_if<std::vector<float>>(&a_data)) {
					S converted;
					for (const auto value : *values) {
						converted.push_back(static_cast<int>(std::lround(value)));
					}
					return converted;
				}
			}
			return std::nullopt;
		}

		// Persisted YAML must name forms as "0xID|Plugin.esp". Runtime-created (0xFF) forms have no
		// plugin and can't survive a restart, so they're written as none rather than crashing.
		static std::string FormToString(const FormRef& a_ref)
		{
			const auto form = a_ref.Get();
			if (!form || !form->GetFile(0)) {
				return "none";
			}
			return Util::GetFormIDString(form);
		}

		static GenericData ConvertToGeneric(const std::string& a_str)
		{
			GenericData value = a_str;
			if (Util::Lower(a_str) == "none") {
				value = FormRef{};
			} else if (const auto form = Util::GetFormFromString(a_str)) {
				value = FormRef::From(form);
			} else if (a_str == "true" || a_str == "false") {
				value = (bool)(a_str == "true");
			} else {
				try {
					return a_str.contains('.') ? GenericData(std::in_place_type<float>, std::stof(a_str)) : GenericData(std::in_place_type<int>, std::stoi(a_str));
				}
				catch (...) {
					return value;
				}
			}

			return value;
		}

		static inline GenericData ParseData(std::string a_raw)
		{
			return ConvertToGeneric(a_raw);
		}

		static inline GenericData ParseData(std::vector<std::string> a_raw)
		{
			if (a_raw.empty()) {
				return std::vector<std::string>{};
			}

			std::vector<GenericData> convertedValues;
			convertedValues.reserve(a_raw.size());

			auto index = ConvertToGeneric(a_raw[0]).index();
			for (const auto& val : a_raw) {
				convertedValues.push_back(ConvertToGeneric(val));
				if (convertedValues.back().index() != index) {
					index = DataType::String;
				}
			}

			switch (index) {
				case DataType::Bool:
					return CreateList<bool>(convertedValues);
				case DataType::Int:
					return CreateList<int>(convertedValues);
				case DataType::Float:
					return CreateList<float>(convertedValues);
				case DataType::Form:
					return CreateList<FormRef>(convertedValues);
				default:
					// Mixed types: keep the raw strings rather than std::get on a mismatched alternative.
					return a_raw;
			}
		}

		template <typename T>
		static inline std::vector<T> CreateList(std::vector<GenericData>& a_values)
		{
			std::vector<T> converted;
			converted.reserve(a_values.size());
			for (const auto& val : a_values) {
				converted.push_back(std::get<T>(val));
			}
			return converted;
		}

		std::unordered_map<std::string, GenericData> _data;
		friend struct YAML::convert<Meta>;
	};
}

namespace YAML
{
	using namespace Adversity;

	template <>
	struct convert<Meta>
	{
		static bool decode(const Node& node, Meta& rhs)
		{
			rhs.Read(node);
			return true;
		}

		static Node encode(const Meta& rhs)
		{
			return rhs.Write();
		}
	};
}
