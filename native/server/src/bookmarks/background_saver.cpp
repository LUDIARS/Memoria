// Domain: memo-and-diary
#include "bookmarks/background_saver.hpp"

#include <exception>
#include <utility>

namespace memoria::server::bookmarks {

namespace {

constexpr std::size_t kWorkers = 2;
constexpr std::size_t kMaxWaiting = 256;

}

BackgroundSaver::BackgroundSaver(BulkSaveDeps deps, portus::Logger log) : deps_(std::move(deps)), log_(std::move(log)), workers_(kWorkers, kMaxWaiting) {}

void BackgroundSaver::save(const std::string& url) {
	if (!workers_.submit([this, url] { save_now(url); })) log_.error("[share] too many pages are waiting to be saved; dropped one");
}

void BackgroundSaver::save_now(const std::string& url) {
	try {
		const portus::Json results = save_urls(deps_, portus::Json::array({ url }));
		for (const portus::Json& result : results.items()) {
			if (const portus::Json* error = result.find("error")) log_.warn("[share] could not save the page: " + error->as_string());
		}
	} catch (const std::exception& error) {
		log_.error(std::string("[share] could not save the page: ") + error.what());
	}
}

}
