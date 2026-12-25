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

BackgroundSaver::BackgroundSaver(BulkSaveDeps deps, push::Notify notify, runtime::StopFlag stop, portus::Logger log)
	: deps_(std::move(deps)), notify_(std::move(notify)), stop_(std::move(stop)), log_(std::move(log)), workers_(kWorkers, kMaxWaiting) {}

void BackgroundSaver::save(const std::string& url) {
	if (workers_.submit([this, url] { save_now(url); })) return;
	log_.error("[share] too many pages are waiting to be saved; dropped one");
	report_failure(url, "保存を待つページが多すぎます");
}

void BackgroundSaver::save_now(const std::string& url) {
	try {
		const portus::Json result = save_url(deps_, url, stop_);
		const portus::Json* const error = result.find("error");
		if (!error) return;
		log_.warn("[share] could not save the page: " + error->as_string());
		report_failure(url, error->as_string());
	} catch (const runtime::Stopped&) {
		report_failure(url, "本体が終わったので、保存を途中でやめました");
	} catch (const std::exception& error) {
		log_.error(std::string("[share] could not save the page: ") + error.what());
		report_failure(url, "保存の途中で失敗しました");
	}
}

void BackgroundSaver::report_failure(const std::string& url, const std::string& reason) {
	notify_({ .title = "⚠ 共有したページを保存できませんでした", .body = js::slice_units(url, kNoticeUrlUnits) + "\n" + reason, .tag = "memoria-share-failed", .url = "/?tab=bookmarks" });
}

}
