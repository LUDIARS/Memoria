// Domain: furusato-gifts
#include "furusato/gift_app.hpp"

#include <chrono>
#include <cstddef>
#include <string>
#include <utility>

#include <portus/util.hpp>

#include "furusato/routes.hpp"
#include "furusato/schema.hpp"

namespace memoria::server::furusato {

GiftApp::GiftApp(GiftAppDeps deps)
	: deps_(std::move(deps)),
	  arrival_watch_("furusato-arrival", [this] {
		  if (!deps_.announce) return;
		  if (const std::size_t count = announce_arrivals(deps_.database, deps_.announce, portus::now_ms()); count > 0) deps_.log.info("[furusato] announced " + std::to_string(count) + " gift(s)");
	  }, deps_.log) {}

bool GiftApp::is_open() const {
	const std::lock_guard lock(mutex_);
	return is_open_;
}

void GiftApp::open() {
	constexpr std::chrono::seconds kFirstWatch{ 3 };
	constexpr std::chrono::hours kWatchInterval{ 6 };
	const std::lock_guard lock(mutex_);
	if (is_open_) return;
	deps_.database.with(ensure_schema);
	arrival_watch_.schedule({ kFirstWatch, kWatchInterval });
	is_open_ = true;
}

http::Routes GiftApp::routes() {
	http::Routes table = page_routes();
	http::append(table, planning_routes(deps_));
	http::append(table, gift_routes(deps_));
	http::append(table, bookmark_routes(deps_));
	for (portus::RouteDef& route : table) {
		route.path = kBasePath + route.path;
		route.handler = [this, inner = std::move(route.handler)](portus::RequestContext& ctx) {
			open();
			return inner(ctx);
		};
	}
	return table;
}

}
