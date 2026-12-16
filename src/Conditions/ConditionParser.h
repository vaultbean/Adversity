#pragma once

#include "ConditionUtil.h"

// stolen from DAV (https://github.com/Exit-9B/DynamicArmorVariants)
namespace Conditions
{
	class ConditionParser
	{
	public:
		using RefMap = std::unordered_map<std::string, RE::TESForm*>;

		// what a list of conditions belongs to, for custom functions that ask (e.g. an event's own context)
		struct Owner
		{
			std::string context;
			std::string id;
		};

		// a function of ours, written in conditions like the game's: Name [arg] op value. It returns the value compared
		using CustomFunction = std::function<float(const std::string& a_arg, const Owner& a_owner)>;

		// what a custom function's condition item carries in its first param
		struct CustomCall
		{
			const CustomFunction* function;
			std::string arg;
			Owner owner;
		};

		// the function id custom functions' items get. The game never sees these items: only Conditional evaluates them
		static constexpr auto kCustomFunction = static_cast<RE::FUNCTION_DATA::FunctionID>(0x7FFF);

		ConditionParser() = delete;

		// a_name is matched case-insensitively and before the game's functions. Register before conditions are parsed
		static void RegisterFunction(const std::string& a_name, CustomFunction a_function);

		static auto Parse(std::string_view a_text, const RefMap& a_refs, const Owner& a_owner = {}) -> RE::TESConditionItem*;

		static inline std::shared_ptr<RE::TESCondition> ParseConditions(const std::vector<std::string>& a_rawConditions, const ConditionParser::RefMap& a_refs, const Owner& a_owner = {})
		{
			auto condition = std::make_shared<RE::TESCondition>();
			RE::TESConditionItem** head = std::addressof(condition->head);
			int numConditions = 0;

			for (auto& text : a_rawConditions) {
				if (text.empty())
					continue;


				if (auto conditionItem = ConditionParser::Parse(text, a_refs, a_owner)) {
					*head = conditionItem;
					head = std::addressof(conditionItem->next);
					numConditions += 1;
				} else {
					logger::info("Aborting condition parsing"sv);
					return nullptr;
				}
			}

			return numConditions ? condition : nullptr;
		}

		static inline RefMap GenerateRefMap(std::unordered_map<std::string, std::string> a_rawRefs)
		{
			ConditionParser::RefMap refMap;
			refMap["PLAYER"] = RE::PlayerCharacter::GetSingleton();

			for (const auto& [key, value] : a_rawRefs) {
				if (const auto form = ConditionUtil::GetFormFromString(value)) {
					refMap[key] = form;
				}
			}

			return refMap;
		}
	private:
		union ConditionParam
		{
			char c;
			std::int32_t i;
			float f;
			RE::TESForm* form;
			RE::BSString* str;
		};

		static auto ParseParam(
			const std::string& a_text,
			RE::SCRIPT_PARAM_TYPE a_type,
			const RefMap& a_refs) -> ConditionParam;

		template <typename T = RE::TESForm>
		static auto LookupForm(const std::string& a_text, const RefMap& a_refs) -> T*
		{
			if (auto it = a_refs.find(a_text); it != a_refs.end()) {
				return it->second->As<T>();
			}

			return ConditionUtil::GetFormFromString<T>(a_text);
		}

		static std::unordered_map<std::string, std::shared_ptr<RE::TESCondition>> _conditionSets;

		// by lowercase name. Function-local, so registering from any file's start-up is safe; nodes don't move, so CustomCall can point in
		static inline std::unordered_map<std::string, CustomFunction>& CustomFunctions()
		{
			static std::unordered_map<std::string, CustomFunction> functions;
			return functions;
		}
	};
}
