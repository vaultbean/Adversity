#include "Util.h"
#include "Events.h"
#include "Serialization.h"

using namespace Adversity;

void Events::RegisterConditions()
{
	// CountCommittedEventsWithTag <tag> op value: how many events in the condition's own context are Selected or Reserved (by base
	// status, so a context's custom statuses count as what they behave as) and have the tag. The event itself never counts
	ConditionParser::RegisterFunction("CountCommittedEventsWithTag", [](const std::string& a_tag, const ConditionParser::Owner& a_owner) {
		return static_cast<float>(Filter([&](Event* a_event) {
			if (a_event->GetId() == a_owner.id)
				return false;
			if (!a_owner.context.empty() && a_event->GetContext() != a_owner.context)
				return false;
			const auto status{ a_event->GetBaseStatus() };
			return (status == Event::Status::Selected || status == Event::Status::Reserved) && a_event->HasTag(a_tag);
		}).size());
	});
}

void Events::Load(std::string a_context, std::string a_pack, std::vector<Event>& a_events, ConditionParser::RefMap& a_refs)
{
	for (auto& event : a_events) {
		// an event whose conditions can't be read is skipped rather than run without them
		try {
			event.Init(a_context, a_pack, a_refs);
		} catch (const std::exception& e) {
			logger::error("skipped event {} in {}: its conditions couldn't be read: {}", event.GetName(), a_pack, e.what());
			continue;
		}
		_events[event.GetId()] = event;

		logger::info("loading event: {}", event.GetId());

		auto ref = GetById(event.GetId());
		_contexts[a_context].push_back(ref);
		_packs[a_pack].push_back(ref);
	}

	for (const auto& [context, _] : _contexts) {
		const std::string file{ std::format("Data/SKSE/AdversityFramework/Contexts/{}/Config/events.yaml", context) };

		if (fs::exists(file)) {
			try {
				Load::Scope scope{ file };
				const auto config = YAML::LoadFile(file);
				if (config && config.IsMap()) {
					for (const auto& entry : config) {
						try {
							Meta data;
							data.Read(entry.second);
							_persistent[entry.first.as<std::string>()] = data;
						} catch (const std::exception& e) {
							logger::warn("{}: skipped an event's config: {}", file, e.what());
						}
					}
				}
			}
			catch (std::exception& e) {
				logger::info("failed to load events config {} due to {}", context, e.what());
			}
			catch (...) {
				logger::info("failed to load events config {}", context);
			}
		}
	}
}

void Events::PersistAll()
{
	for (const auto& [id, persist] : _dirty) {
		if (!persist)
			continue;

		std::unordered_map<std::string, Meta> data;
		for (const auto& ev : _contexts[id]) {
			if (_persistent.count(ev->GetId())) {
				data[ev->GetId()] = _persistent[ev->GetId()];
			}
		}

		YAML::Node node{ data };

		const std::string file{ std::format("Data/SKSE/AdversityFramework/Contexts/{}/Config/events.yaml", id) };
		std::ofstream fout(file);
		fout << node;
	}
}

void Events::Save(SKSE::SerializationInterface* a_intfc)
{
	Serialization::Write(a_intfc, _runtime.size());
	for (const auto& [id, data] : _runtime) {
		Serialization::Write(a_intfc, id);
		data.Serialize(a_intfc);
	}
}

void Events::Load(SKSE::SerializationInterface* a_intfc)
{
	auto size = Serialization::Read<std::size_t>(a_intfc);
	for (; size > 0; size--) {
		const auto id = Serialization::Read<std::string>(a_intfc);
		Meta meta{ a_intfc };
		_runtime[id] = meta;
	}
}

void Events::Revert()
{
	_runtime.clear();
}

Event* Events::GetById(std::string a_id)
{
	a_id = Util::Lower(a_id);
	return _events.count(a_id) ? &_events[a_id] : nullptr;
}

std::vector<Event*> Events::GetByIds(std::vector<std::string> a_ids)
{
	std::vector<Event*> events;

	for (auto id : a_ids) {
		if (auto ev = GetById(id))
			events.push_back(ev);
	}

	return events;
}

std::vector<Event*> Events::GetInContext(std::string a_context)
{
	const auto id{ Util::Lower(a_context) };
	return _contexts.count(id) ? _contexts[id] : std::vector<Event*>{};
}

std::vector<Event*> Events::GetInPack(std::string a_pack)
{
	const auto id{ Util::Lower(a_pack) };
	return _packs.count(id) ? _packs[id] : std::vector<Event*>{};
}

std::vector<std::string> Events::GetIds(std::vector<Event*> a_events)
{
	std::vector<std::string> ids;
	for (auto ev : a_events) {
		ids.push_back(ev->GetId());
	}

	return ids;
}

std::vector<Event*> Events::Filter(std::function<bool(Event* a_event)> a_check)
{
	std::vector<Event*> filtered;

	for (auto& [_, event] : _events) {
		if (a_check(&event))
			filtered.push_back(&event);
	}

	return filtered;
}

std::vector<Event*> Events::Filter(std::vector<Event*> a_events, std::function<bool(Event* a_event)> a_check)
{
	std::vector<Event*> filtered;

	for (auto& event : a_events) {
		if (a_check(event))
			filtered.push_back(event);
	}

	return filtered;
}
