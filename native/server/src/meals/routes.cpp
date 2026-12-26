// Domain: environment-sensing
#include "meals/routes.hpp"

#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "meals/additions.hpp"
#include "meals/input.hpp"
#include "meals/store.hpp"
#include "meals/upload.hpp"
#include "meals/writing.hpp"

namespace memoria::server::meals {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kMaxListed = 500;

Reply disabled() {
	return http::error_reply("meals are disabled", 403);
}

Reply hidden() {
	return http::error_reply("meals are hidden", 403);
}

Reply not_found() {
	return http::error_reply("not found", 404);
}

//本文。JSON でなければ断る
Json required_body(const RequestContext& ctx) {
	std::optional<Json> body = read_body(ctx);
	if (!body) throw chains::invalid_argument("json body required");
	return *std::move(body);
}

//write(db, 要求) で書き、LLM に聞くことを裏へ積む
template <class Write>
Reply write_and_ask(const MealDeps& deps, const RequestContext& ctx, int status, Write write) {
	try {
		const Written written = deps.database.with([&](db::Database& db) {
			require_enabled(db);
			return write(db, ctx);
		});
		enqueue(deps, written.next);
		return meal_reply(written.meal, status);
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
}

Reply add_manual(const MealDeps& deps, const RequestContext& ctx) {
	return write_and_ask(deps, ctx, 201, [](db::Database& db, const RequestContext& request) { return add_by_hand(db, required_body(request)); });
}

Reply edit_meal(const MealDeps& deps, const RequestContext& ctx) {
	return write_and_ask(deps, ctx, 200, [](db::Database& db, const RequestContext& request) {
		const double id = http::number_param(request, "id");
		(void)require_meal(db, id);
		return edit(db, id, required_body(request));
	});
}

Reply add_item(const MealDeps& deps, const RequestContext& ctx) {
	return write_and_ask(deps, ctx, 200, [](db::Database& db, const RequestContext& request) {
		const double id = http::number_param(request, "id");
		(void)require_meal(db, id);
		return add_addition(db, id, required_body(request));
	});
}

Reply list_meals(const MealDeps& deps, const RequestContext& ctx) {
	const Period period{ http::text_query(ctx, "from"), http::text_query(ctx, "to") };
	const double limit = http::js_min(http::number_query(ctx, "limit", 100), kMaxListed);
	const double offset = http::js_max(http::number_query(ctx, "offset", 0), 0);
	return deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_visible")) return http::json_reply(Json::object({ { "meals", Json::array() }, { "total", 0 } }));
		return http::json_reply(Json::object({ { "meals", list(db, period, limit, offset) }, { "total", count(db, period) } }));
	});
}

//見せてよければ meal に行を入れる。だめなら、断る応答を返す
std::optional<Reply> find_visible(const MealDeps& deps, const RequestContext& ctx, Json& meal) {
	return deps.database.with([&](db::Database& db) -> std::optional<Reply> {
		if (!is_on(db, "meals_visible")) return hidden();
		meal = find(db, http::number_param(ctx, "id"));
		return meal.is_null() ? std::optional(not_found()) : std::nullopt;
	});
}

Reply show(const MealDeps& deps, const RequestContext& ctx) {
	Json meal;
	if (auto refusal = find_visible(deps, ctx, meal)) return std::move(*refusal);
	return meal_reply(meal);
}

Reply show_photo(const MealDeps& deps, const RequestContext& ctx) {
	Json meal;
	if (auto refusal = find_visible(deps, ctx, meal)) return std::move(*refusal);
	const std::string& name = meal.at("photo_path").as_string();
	if (name.empty()) return http::error_reply("no photo", 404);
	std::optional<std::string> bytes = deps.photos.read(name);
	if (!bytes) return http::error_reply("photo missing", 404);
	return Reply(200, std::move(*bytes), { { "content-type", std::string(photo_content_type(name)) }, { "cache-control", "private, max-age=86400" } });
}

Reply erase(const MealDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	std::string photo;
	Reply reply = deps.database.with([&](db::Database& db) {
		if (!is_on(db, "meals_enabled")) return disabled();
		const Json meal = find(db, id);
		if (meal.is_null()) return not_found();
		photo = meal.at("photo_path").as_string();
		remove(db, id);
		return http::json_reply(Json::object({ { "ok", true } }));
	});
	try {
		deps.photos.remove(photo);
	} catch (const std::exception& error) {
		deps.log.warn("[meal#" + js::to_string(Json(id)) + "] failed to delete photo: " + error.what());
	}
	return reply;
}

Reply analyze(const MealDeps& deps, const RequestContext& ctx) {
	Reply reply = write_and_ask(deps, ctx, 200, [](db::Database& db, const RequestContext& request) { return analyze_again(db, http::number_param(request, "id")); });
	if (reply.status != 200) return reply;
	Json body = Json::parse(reply.body);
	body.set("queued", true);
	return http::json_reply(body);
}

//---- チェーン

const chains::Part kSave{ .name = "save", .failure = "storage-failed", .effect = portus::UnitEffect::committed };

//解析は 1 件ずつなので、期限は、先に並んだ 7 件の分も含む
chains::Operation operation(std::uint16_t number, const char* root, std::int64_t timeout_ms) {
	return { .number = number, .root = root, .timeout_ms = timeout_ms, .lane = kMealLane, .max_running = 8, .is_durable = true };
}
constexpr std::int64_t kWithPhotoMs = 730'000;
constexpr std::int64_t kWithNameMs = 490'000;

//頼みを受けてから書くまでに、消されたか、書けなくなった
chains::Failure as_failure(const chains::Refusal& refusal) {
	constexpr int kServerSide = 500;
	return refusal.status() >= kServerSide ? chains::Failure("storage-failed", true, refusal.what()) : chains::Failure("not-found", false, refusal.what());
}

using Write = std::function<Written()>;

Json write_in_units(const MealDeps& deps, const Write& write, Failing failing, chains::Work& work, chains::Step& step) {
	const Written written = step.run(kSave, [&](chains::Step& unit) {
		try {
			Written out = write();
			unit.result(Json::object({ { "meal", meal_in_envelope(out.meal) } }));
			return out;
		} catch (const chains::Refusal& refusal) {
			throw as_failure(refusal);
		}
	});
	work.writes_to(js::to_string(written.meal.at("id")));
	ask_in_turn(deps, written.next, failing, step);
	const Json meal = deps.database.with([&](db::Database& db) { return find(db, written.next.meal_id); });
	return Json::object({ { "meal", meal_in_envelope(meal) } });
}

chains::Order order_of(const MealDeps& deps, std::string target, Failing failing, Write write) {
	return { std::move(target), [deps, failing, write = std::move(write)](const chains::WorkPtr& work) {
		deps.chains.run_in_background(work, [deps, failing, write, &asked = *work](chains::Step& step) { return write_in_units(deps, write, failing, asked, step); });
	} };
}

//封筒の決まりで小数を送れないので、緯度と経度は文字列で受ける
Json with_place_numbers(Json params) {
	for (const char* name : { "lat", "lon" }) {
		const Json& written = params.at(name);
		if (!written.is_string()) continue;
		const std::optional<double> number = portus::js_number(written.as_string());
		if (written.as_string().empty() || !number || !std::isfinite(*number)) throw chains::invalid_argument(std::string(name) + " must be a number");
		params.set(name, *number);
	}
	return params;
}

chains::Order order_with_photo(const MealDeps& deps, const RequestContext& ctx, const Json&) {
	deps.database.with(require_enabled);
	const auto entry = std::make_shared<const PhotoEntry>(read_photo_entry(ctx));
	return order_of(deps, "", Failing::is_reported, [deps, entry] { return add_with_photo(deps, *entry); });
}

chains::Order order_by_hand(const MealDeps& deps, const RequestContext&, const Json& params) {
	deps.database.with(require_enabled);
	const Json body = with_place_numbers(params);
	check_manual(body);
	return order_of(deps, "", Failing::is_reported, [deps, body] { return deps.database.with([&](db::Database& db) { return add_by_hand(db, body); }); });
}

void require_editable(const MealDeps& deps, double id) {
	deps.database.with([&](db::Database& db) {
		require_enabled(db);
		(void)require_meal(db, id);
	});
}

chains::Order order_edit(const MealDeps& deps, const RequestContext& ctx, const Json& params) {
	const double id = http::number_param(ctx, "id");
	require_editable(deps, id);
	const Json body = with_place_numbers(params);
	return order_of(deps, "", Failing::is_reported, [deps, id, body] { return deps.database.with([&](db::Database& db) { return edit(db, id, body); }); });
}

chains::Order order_addition(const MealDeps& deps, const RequestContext& ctx, const Json& params) {
	const double id = http::number_param(ctx, "id");
	require_editable(deps, id);
	check_addition(params);
	return order_of(deps, "", Failing::is_reported, [deps, id, params] { return deps.database.with([&](db::Database& db) { return add_addition(db, id, params); }); });
}

//同じ食事を調べている仕事があれば、そこへ相乗りする
chains::Order order_analysis(const MealDeps& deps, const RequestContext& ctx, const Json&) {
	const double id = http::number_param(ctx, "id");
	require_editable(deps, id);
	return order_of(deps, js::to_string(Json(id)), Failing::stops_chain, [deps, id] { return deps.database.with([&](db::Database& db) { return analyze_again(db, id); }); });
}

}

http::Routes routes(const MealDeps& deps) {
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const MealDeps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	const auto prepared = [&](chains::Order (*prepare)(const MealDeps&, const RequestContext&, const Json&)) -> chains::Prepare {
		return [deps, prepare](const RequestContext& ctx, const Json& params) { return prepare(deps, ctx, params); };
	};
	http::Routes out = {
		chains::with_chain(route("POST", "/api/meals", receive_photo).with_body_limit(kMaxUploadBytes), operation(0x1860, "meal-photo", kWithPhotoMs), prepared(order_with_photo), deps.chains, chain_start_of_form),
		chains::with_chain(route("POST", "/api/meals/manual", add_manual), operation(0x1861, "meal-manual", kWithNameMs), prepared(order_by_hand), deps.chains),
		route("GET", "/api/meals", list_meals),
		route("GET", "/api/meals/{id}", show),
		route("GET", "/api/meals/{id}/photo", show_photo),
		route("PATCH", "/api/meals/{id}", edit_meal),
		chains::chain_only("/api/meals/{id}", operation(0x1862, "meal-edit", kWithNameMs), prepared(order_edit), deps.chains),
		route("DELETE", "/api/meals/{id}", erase),
		chains::with_chain(route("POST", "/api/meals/{id}/reanalyze", analyze), operation(0x1863, "meal-reanalyze", kWithPhotoMs), prepared(order_analysis), deps.chains),
		chains::with_chain(route("POST", "/api/meals/{id}/additions", add_item), operation(0x1864, "meal-addition", kWithNameMs), prepared(order_addition), deps.chains),
	};
	http::append(out, addition_routes(deps));
	return out;
}

}
