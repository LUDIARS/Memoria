// Domain: location-and-presence
#include "place_names/resolver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <exception>
#include <string>
#include <utility>
#include <vector>

#include "runtime/wait.hpp"
#include "settings/store.hpp"

namespace memoria::server::place_names {

using portus::Json;

namespace {

//続けて届いた点は順に調べる。同じ場所の 2 点目は、1 点目の結果を使えばよい
constexpr std::size_t kWorkers = 1;
constexpr std::size_t kMaxWaiting = 1000;
constexpr std::chrono::seconds kBacklogDelay{ 5 };		//起動してすぐの混み合いを避ける
constexpr double kBacklogLimit = 100;
constexpr double kBacklogStepMs = 200;
constexpr double kMaxStepMs = 60'000;

bool has_text(const std::optional<std::string>& text) {
	return text && !text->empty();
}

bool has_place(const Resolution& resolution) {
	return has_text(resolution.name) || has_text(resolution.address);
}

std::chrono::milliseconds step_of(double step_ms) {
	return std::chrono::milliseconds(step_ms > 0 ? static_cast<std::int64_t>(std::min(step_ms, kMaxStepMs)) : 0);
}

}

Resolver::Resolver(ResolverDeps deps)
	: deps_(std::move(deps)), errors_(deps_.log), google_(deps_.env, deps_.stop, errors_), backlog_("[place-resolver] backfill", [this] { resolve_backlog(); }, deps_.log),
	  worker_(kWorkers, kMaxWaiting) {}

void Resolver::start() {
	backlog_.schedule({ .first_delay = kBacklogDelay });
}

void Resolver::resolve_backlog() {
	const std::vector<Fix> fixes = unresolved_fixes(kBacklogLimit);
	if (fixes.empty()) return;
	const std::size_t failed = resolve_each(fixes, kBacklogStepMs, deps_.stop);
	deps_.log.info("[place-resolver] backfill: processed=" + std::to_string(fixes.size()) + " failed=" + std::to_string(failed));
}

void Resolver::resolve_in_background(const Fix& fix) {
	const bool accepted = worker_.submit([this, fix] {
		try {
			deps_.publish(fix.id, resolve(fix));
		} catch (const runtime::Stopped&) {
			//調べていないままなので、次の起動で調べる
		} catch (const std::exception& error) {
			deps_.log.warn("[place-resolver] id=" + std::to_string(fix.id) + " failed: " + error.what());
		}
	});
	if (!accepted) deps_.log.warn("[place-resolver] 待っている点が多すぎるので、id=" + std::to_string(fix.id) + " は後回しにします");
}

std::vector<Fix> Resolver::unresolved_fixes(double limit) const {
	return deps_.database.with([&](db::Database& db) { return unresolved(db, limit); });
}

std::size_t Resolver::resolve_each(std::span<const Fix> fixes, double step_ms, const runtime::StopFlag& stop) const {
	std::size_t failed = 0;
	for (const Fix& fix : fixes) {
		const Resolution resolution = resolve(fix);
		if (resolution.source == "failed") ++failed;
		deps_.publish(fix.id, resolution);
		runtime::wait_for(step_of(step_ms), stop);
	}
	return failed;
}

Resolution Resolver::resolve(const Fix& fix) const {
	const std::optional<Resolution> known = deps_.database.with([&](db::Database& db) -> std::optional<Resolution> {
		switch (progress_of(db, fix.id)) {
		case Progress::missing: return Resolution{};
		case Progress::resolved: return Resolution{ {}, {}, "cached" };		//名前は画面がもう持っているので、付けない
		case Progress::open: break;
		}
		std::optional<Resolution> nearby = known_nearby(db, fix.at);
		if (!nearby || !has_place(*nearby)) return std::nullopt;
		save(db, fix.id, *nearby);
		return nearby;
	});
	if (known) return *known;
	Resolution resolution = ask_google(fix.at);
	deps_.database.with([&](db::Database& db) { save(db, fix.id, resolution); });
	return resolution;
}

Resolution Resolver::ask_google(const geo::Point& at) const {
	const std::string api_key = deps_.database.with(settings::load).text("maps.api_key");
	if (api_key.empty()) return {};
	if (std::optional<Place> place = google_.nearby(at, api_key)) {
		Resolution found{ std::move(place->name), std::move(place->address), "places" };
		if (has_place(found)) return found;
	}
	if (std::optional<std::string> address = google_.address_of(at, api_key); has_text(address)) return { std::nullopt, std::move(address), "geocode" };
	return {};
}

}
