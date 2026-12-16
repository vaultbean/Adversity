#pragma once

// Lenient reading of config YAML. A bad or missing field loses only that field, and a bad list entry only that entry, each
// logged with the file being read; a record is dropped only when its most critical data is missing (its decoder returns
// false). yaml-cpp throws when a missing node is indexed or a required value doesn't convert, which would otherwise take the
// whole file down with it
namespace Adversity::Load
{
	inline thread_local std::string current;

	// the file being read, for log lines
	inline const std::string& Where() { return current; }

	// sets the file being read for as long as it lives
	class Scope
	{
	public:
		explicit Scope(std::string a_file) :
			_previous(std::exchange(current, std::move(a_file))) {}
		~Scope() { current = std::move(_previous); }
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;

	private:
		std::string _previous;
	};

	// a map's child, or an empty node when there's no map to look in
	inline YAML::Node Child(const YAML::Node& a_node, const char* a_key)
	{
		if (a_node && a_node.IsMap()) {
			return a_node[a_key];
		}
		return YAML::Node{};
	}

	inline bool Has(const YAML::Node& a_node, const char* a_key)
	{
		const auto child = Child(a_node, a_key);
		return child && !child.IsNull();
	}

	// a value, or a_fallback when it's missing or can't be read as a T (logged)
	template <class T>
	inline T Value(const YAML::Node& a_node, const char* a_key, T a_fallback)
	{
		const auto child = Child(a_node, a_key);
		if (!child || child.IsNull()) {
			return a_fallback;
		}
		try {
			return child.as<T>();
		} catch (const std::exception& e) {
			logger::warn("{}: ignored {}, which isn't valid: {}", Where(), a_key, e.what());
			return a_fallback;
		}
	}

	// the entries of a list that can be read as a T; one that can't is logged and skipped. A single value is a list of one
	template <class T>
	inline std::vector<T> List(const YAML::Node& a_node, std::string_view a_what = "entry")
	{
		std::vector<T> items;
		if (!a_node || a_node.IsNull()) {
			return items;
		}

		// a decoder that turns an entry down logs why itself
		const auto read = [&](const YAML::Node& a_entry, std::size_t a_index) {
			try {
				T item{};
				if (YAML::convert<T>::decode(a_entry, item)) {
					items.push_back(std::move(item));
				} else {
					logger::warn("{}: skipped {} #{}", Where(), a_what, a_index + 1);
				}
			} catch (const std::exception& e) {
				logger::warn("{}: skipped {} #{}: {}", Where(), a_what, a_index + 1, e.what());
			}
		};

		if (a_node.IsSequence()) {
			std::size_t index = 0;
			for (const auto& entry : a_node) {
				read(entry, index++);
			}
		} else {
			read(a_node, 0);
		}
		return items;
	}

	template <class T>
	inline std::vector<T> List(const YAML::Node& a_node, const char* a_key, std::string_view a_what)
	{
		return List<T>(Child(a_node, a_key), a_what);
	}

	inline std::vector<std::string> Strings(const YAML::Node& a_node, const char* a_key)
	{
		return List<std::string>(Child(a_node, a_key), a_key);
	}
}
