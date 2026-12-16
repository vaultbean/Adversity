#include "Statuses.h"
#include "Util.h"

using namespace Adversity;

void Statuses::Load(const std::string& a_context)
{
	const auto context{ Util::Lower(a_context) };
	std::vector<Custom> custom;

	const auto file{ std::format("Data/SKSE/AdversityFramework/Contexts/{}/Config/statuses.yaml", context) };

	if (fs::exists(file)) {
		try {
			Load::Scope scope{ file };
			const auto nodes = YAML::LoadFile(file);

			for (const auto& node : nodes) {
				const auto edid = Load::Value<std::string>(node, "global", "");
				const auto as = Load::Value<std::string>(node, "as", "");

				const auto global = RE::TESForm::LookupByEditorID<RE::TESGlobal>(edid);
				if (!global) {
					logger::error("statuses {}: no global {}", context, edid);
					continue;
				}

				const auto base = magic_enum::enum_cast<Event::Status>(as, magic_enum::case_insensitive);
				if (!base) {
					logger::error("statuses {}: {} behaves as unknown status '{}'", context, edid, as);
					continue;
				}

				const int value = static_cast<int>(global->value);
				if (value <= kMaxCore) {
					logger::error("statuses {}: {} = {} is in the core range (0-{})", context, edid, value, kMaxCore);
					continue;
				}

				const auto dupe = std::ranges::find_if(custom, [value](const Custom& c) { return static_cast<int>(c.global->value) == value; });
				if (dupe != custom.end()) {
					logger::error("statuses {}: {} = {} is already {}", context, edid, value, dupe->global->GetFormEditorID());
					continue;
				}

				custom.push_back({ global, *base });
				logger::info("statuses {}: {} = {} behaves as {}", context, edid, value, magic_enum::enum_name(*base));
			}
		} catch (std::exception& e) {
			logger::error("failed to load statuses {}: {}", context, e.what());
		}
	}

	std::unique_lock lock{ _mutex };
	_custom[context] = std::move(custom);
}

bool Statuses::GetBase(const std::string& a_context, int a_value, Event::Status& a_base)
{
	if (a_value >= 0 && a_value <= kMaxCore) {
		if (const auto core = magic_enum::enum_cast<Event::Status>(a_value)) {
			a_base = *core;
			return true;
		}
		return false;
	}

	std::shared_lock lock{ _mutex };
	const auto iter = _custom.find(Util::Lower(a_context));
	if (iter == _custom.end()) {
		return false;
	}

	for (const auto& c : iter->second) {
		if (static_cast<int>(c.global->value) == a_value) {
			a_base = c.base;
			return true;
		}
	}

	return false;
}

bool Statuses::IsKnown(const std::string& a_context, int a_value)
{
	Event::Status base;
	return GetBase(a_context, a_value, base);
}
