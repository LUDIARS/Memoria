// Domain: daily-briefing
#include "roadmap/routes.hpp"

#include <concepts>
#include <exception>
#include <filesystem>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "roadmap/aggregate.hpp"
#include "roadmap/public_goals.hpp"

namespace memoria::server::roadmap {

using portus::RequestContext;

namespace {

constexpr const char* kDefaultRoot = "E:/Document/Ars";

std::filesystem::path ludiars_root(const EnvLookup& env) {
	return std::filesystem::absolute(shared::path_from_utf8(env("LUDIARS_ROOT").value_or(kDefaultRoot))).lexically_normal();
}

std::filesystem::path public_services_file(const EnvLookup& env) {
	if (const auto given = env("LUDIARS_PAGES_SERVICES_PATH")) return shared::path_from_utf8(*given);
	return ludiars_root(env) / "LUDIARS" / "docs" / "data" / "services.json";
}

template <std::invocable F>
portus::Reply or_unavailable(F&& build) {
	try {
		return http::json_reply(build());
	} catch (const std::exception& error) {
		return http::error_reply(error.what(), 503);
	}
}

}

http::Routes routes(EnvLookup env) {
	return {
		portus::RouteDef("GET", "/api/roadmaps", [env](RequestContext& ctx) {
			const auto month = http::text_query(ctx, "month");
			if (month && !is_month(*month)) return http::error_reply("month must be YYYY-MM", 400);
			return or_unavailable([&] { return aggregate(ludiars_root(env), month, portus::now_ms()); });
		}),
		portus::RouteDef("GET", "/api/public-goals", [env](RequestContext&) {
			return or_unavailable([&] { return load_public_goals(public_services_file(env)); });
		}),
	};
}

}
