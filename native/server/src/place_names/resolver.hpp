// Domain: location-and-presence
#pragma once
//GPS の点を、日本語の場所の名前にする (server/lib/place-resolver.ts)。近くの分かっている点 → 施設 → 住所の順
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "place_names/google_places.hpp"
#include "place_names/recent_errors.hpp"
#include "place_names/store.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::place_names {

struct ResolverDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	runtime::StopFlag stop;
	//1 点ごとの結果を画面へ知らせる。どのスレッドからも呼ぶ
	std::function<void(std::int64_t id, const Resolution& resolution)> publish;
	portus::Logger log;
};

class Resolver {
public:
	explicit Resolver(ResolverDeps deps);

	//前に調べられなかった点を、少し待ってから 1 度だけ調べる
	void start();
	//届いたばかりの点を、届けた端末を待たせずに調べる
	void resolve_in_background(const Fix& fix);
	//まだ調べていない点。新しい順に limit 件
	[[nodiscard]] std::vector<Fix> unresolved_fixes(double limit) const;
	//渡した点を順に、1 件ごとに step_ms ずつ空けて調べる。戻り値は、名前の分からなかった数
	std::size_t resolve_each(std::span<const Fix> fixes, double step_ms, const runtime::StopFlag& stop) const;
	[[nodiscard]] portus::Json recent_errors() const { return errors_.list(); }

	//起動のあとの分を待つ。App の停止の印を立ててから呼ぶ
	void stop() { backlog_.stop(); }

private:
	[[nodiscard]] Resolution resolve(const Fix& fix) const;
	[[nodiscard]] Resolution ask_google(const geo::Point& at) const;
	void resolve_backlog();

	const ResolverDeps deps_;
	RecentErrors errors_;
	const GooglePlaces google_;
	runtime::PeriodicTask backlog_;
	portus::ThreadPool worker_;		//最後に置く (破棄のときに、動いている仕事が終わるのを待つ)
};

}
