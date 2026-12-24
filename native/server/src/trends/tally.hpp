// Domain: usage-trends
#pragma once
//名前ごとに数える表。同じ順位のものは、初めて出てきた順に並ぶ (JavaScript の Map と、安定な sort と同じ)
#include <algorithm>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace memoria::server::trends {

template <class T>
class Tally {
public:
	using Entry = std::pair<std::string, T>;

	T& operator[](const std::string& name) {
		const auto [found, added] = positions_.try_emplace(name, entries_.size());
		if (added) entries_.emplace_back(name, T{});
		return entries_[found->second].second;
	}

	[[nodiscard]] const std::vector<Entry>& entries() const { return entries_; }

	//comes_first(a, b) の順に並べた、先頭の limit 件
	template <class Order>
	[[nodiscard]] std::vector<Entry> top(std::size_t limit, Order comes_first) const {
		std::vector<Entry> sorted = entries_;
		std::ranges::stable_sort(sorted, comes_first, &Entry::second);
		if (sorted.size() > limit) sorted.resize(limit);
		return sorted;
	}

private:
	std::vector<Entry> entries_;
	std::unordered_map<std::string, std::size_t> positions_;
};

}
