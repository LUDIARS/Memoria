// Domain: memo-and-diary
#include "bookmarks/summary_notices.hpp"

#include <cstddef>
#include <utility>

#include "js/text.hpp"

namespace memoria::server::bookmarks {

namespace {

constexpr std::size_t kTitleUnits = 60;

push::Notice notice_of(const std::vector<std::string>& titles) {
	push::Notice notice{ .title = "📚 AI 要約完了 (" + std::to_string(titles.size()) + " 件)", .body = {}, .tag = "memoria-bookmark-summary", .url = "/?tab=bookmarks" };
	for (const std::string& title : titles) notice.body += (notice.body.empty() ? "・" : "\n・") + js::slice_units(title, kTitleUnits);
	return notice;
}

}

SummaryNotices::SummaryNotices(push::Notify notify, portus::Logger log, std::chrono::milliseconds patience)
	: notify_(std::move(notify)), patience_(patience), timer_("summary notices", [this] { flush(); }, std::move(log)) {}

void SummaryNotices::add(const std::string& title) {
	std::size_t count = 0;
	{
		const std::lock_guard lock(mutex_);
		titles_.push_back(title.empty() ? "(untitled)" : title);
		count = titles_.size();
	}
	if (count >= kBatchSize) {
		timer_.pause();
		flush();
	} else if (count == 1) timer_.schedule({ .first_delay = patience_, .interval = {} });
}

void SummaryNotices::flush() {
	std::vector<std::string> titles;
	{
		const std::lock_guard lock(mutex_);
		titles.swap(titles_);
	}
	if (!titles.empty()) notify_(notice_of(titles));
}

}
