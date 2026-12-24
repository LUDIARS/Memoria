// Domain: books
#include "books/watch.hpp"

#include <algorithm>
#include <map>
#include <utility>

#include <portus/text.hpp>

#include "books/names.hpp"
#include "books/shelf.hpp"
#include "js/sort_key.hpp"

namespace memoria::server::books {

namespace {

class Tally {
public:
	void add(WatchKind kind, const std::string& value, double rating) {
		constexpr std::size_t kLeastUnits = 2;
		const std::string name(portus::ecma_trim(value));
		if (portus::utf16_length(name) < kLeastUnits) return;
		const auto [found, is_new] = places_.try_emplace({ kind, name }, targets_.size());
		if (is_new) targets_.push_back({ kind, name, 0, rating });
		WatchTarget& target = targets_[found->second];
		++target.book_count;
		target.top_rating = std::max(target.top_rating, rating);
	}
	[[nodiscard]] std::vector<WatchTarget> take() { return std::move(targets_); }

private:
	std::vector<WatchTarget> targets_;		//見つけた順
	std::map<std::pair<WatchKind, std::string>, std::size_t> places_;
};

bool is_before(const WatchTarget& left, const WatchTarget& right) {
	if (left.book_count != right.book_count) return left.book_count > right.book_count;
	if (left.top_rating != right.top_rating) return left.top_rating > right.top_rating;
	return left.value != right.value && js::sorts_before(left.value, right.value);
}

}

const char* name_of(WatchKind kind) {
	return kind == WatchKind::author ? "author" : "series";
}

portus::Json to_json(const WatchTarget& target) {
	return portus::Json::object({ { "kind", name_of(target.kind) }, { "value", target.value }, { "bookCount", target.book_count }, { "topRating", target.top_rating } });
}

std::vector<WatchTarget> watch_targets(db::Database& db, const Config& config) {
	constexpr double kMaxBooks = 1000;
	Tally tally;
	for (const Book& book : list(db, { .min_rating = config.watch_min_rating, .words = {}, .tag = {}, .limit = kMaxBooks })) {
		const double rating = book.rating.value_or(config.watch_min_rating);
		for (const std::string& author : book.authors) tally.add(WatchKind::author, author, rating);
		const std::optional<std::string> series = book.series ? book.series : guess_series(book.title);
		if (series) tally.add(WatchKind::series, *series, rating);
	}
	std::vector<WatchTarget> targets = tally.take();
	std::ranges::stable_sort(targets, is_before);
	if (targets.size() > static_cast<std::size_t>(config.max_watch_targets)) targets.resize(static_cast<std::size_t>(config.max_watch_targets));
	return targets;
}

}
