#include "Event.h"
#include "Statuses.h"

using namespace Adversity;

Event::Status Event::GetBaseStatus()
{
	const int raw = GetRawStatus();

	Status base;
	if (Statuses::GetBase(_context, raw, base)) {
		return base;
	}

	logger::warn("{} has status {}, which {} doesn't declare: resetting it to enabled", _id, raw, _context);
	SetStatus(Status::Enabled);
	return Status::Enabled;
}

bool Event::HasTags(std::vector<std::string> a_tags, bool a_all) const
{
	if (a_all) {
		for (const auto& tag : a_tags) {
			if (!HasTag(tag))
				return false;
		}

		return true;
	} else {
		for (const auto& tag : a_tags) {
			if (HasTag(tag))
				return true;
		}

		return false;
	}
}

bool Event::HasTag(std::string a_tag) const
{
	return _tags.contains(Util::Lower(a_tag));
}

bool Event::ReqsMet()
{
	const auto handler = RE::TESDataHandler::GetSingleton();

	for (const auto& req : _reqs) {
		if (!handler->LookupModByName(req)) {
			return false;
		}
	}

	return true;
}

bool Event::Conflicts(Event* a_other)
{
	if (_excludes.contains(a_other->GetId()) || a_other->_excludes.contains(GetId()))
		return true;

	for (auto thisConflict : _conflicts) {
		for (auto otherConflict : a_other->_conflicts) {
			if (thisConflict.With(otherConflict) || otherConflict.With(thisConflict))
				return true;
		}
	}

	return false;
}

bool Conflict::With(const Conflict& a_other)
{
	if (!locations.empty() && !a_other.locations.empty()) {
		bool overlap = false;
		for (const auto& loc : locations) {
			if (a_other.locations.contains(loc)) {
				overlap = true;
				break;
			}
		}

		for (const auto& loc : a_other.locations) {
			if (locations.contains(loc)) {
				overlap = true;
				break;
			}
		}

		if (!overlap) {
			return false;
		}
	}

	if (type == Type::Filth && a_other.type == Type::Clean) {
		return true;
	}

	if (type == Type::Wear && a_other.type == Type::Wear) {
		for (const auto slot : slots) {
			if (a_other.slots.contains(slot))
				return true;
		}
	}

	if (type == Type::Naked && a_other.type == Type::Naked) {
		return true;
	}

	if (type == Type::Outfit && a_other.type == Type::Naked) {
		return true;
	}

	if (type == Type::HeavyBondage && a_other.type == Type::HeavyBondage) {
		return true;
	}

	if (type == Type::Outfit && a_other.type == Type::Outfit) {
		return true;
	}

	return false;
}