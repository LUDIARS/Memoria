// Domain: memo-and-diary
#include "bookmarks/background_saver.hpp"

#include <exception>
#include <utility>

#include "js/text.hpp"

namespace memoria::server::bookmarks {

namespace {

constexpr std::size_t kWorkers = 2;
constexpr std::size_t kMaxWaiting = 256;
constexpr std::size_t kNoticeUrlUnits = 120;

}

BackgroundSaver::BackgroundSaver(BulkSaveDeps deps, push::Notify notify, portus::Logger log) : deps_(std::move(deps)), notify_(std::move(notify)), log_(std::move(log)), workers_(kWorkers, kMaxWaiting) {}

void BackgroundSaver::save(const std::string& url) {
	if (workers_.submit([this, url] { save_now(url); })) return;
	log_.error("[share] too many pages are waiting to be saved; dropped one");
	report_failure(url, "保存を待つページが多すぎます");
}

void BackgroundSaver::save_now(const std::string& url) {
	try {
		const portus::Json results = save_urls(deps_, portus::Json::array({ url }));
		for (const portus::Json& result : results.items()) {
			const portus::Json* error = result.find("error");
			if (!error) continue;
			log_.warn("[share] could not save the page: " + error->as_string());
			report_failure(url, error->as_string());
		}
	} catch (const std::exception& error) {
		log_.error(std::string("[share] could not save the page: ") + error.what());
		report_failure(url, "保存の途中で失敗しました");
	}
}

void BackgroundSaver::report_failure(const std::string& url, const std::string& reason) {
	notify_({ .title = "⚠ 共有したページを保存できませんでした", .body = js::slice_units(url, kNoticeUrlUnits) + "\n" + reason, .tag = "memoria-share-failed", .url = "/?tab=bookmarks" });
}

}
