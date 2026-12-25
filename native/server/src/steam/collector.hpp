// Domain: activity-tracking
#pragma once
//遊んだ時間の控えを取り、名前の分からない番号をストアで引く (server/lib/activity-sampler.ts の Steam の分)
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "runtime/periodic_task.hpp"
#include "runtime/stop.hpp"
#include "steam/web_api.hpp"

namespace memoria::server::steam {

struct CollectorDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	runtime::StopFlag stop;
	//名前の分かったゲームを、使ったアプリの辞書にも載せる (DB の鍵の中で呼ぶ)
	std::function<void(db::Database&, double appid, const StoreApp&)> register_application;
	portus::Logger log;
};

class Collector {
public:
	explicit Collector(CollectorDeps deps);

	//API の鍵があれば API、無いか失敗すれば、この PC の Steam のファイルから控えを取る。
	//{ source: "api" | "vdf" | "none", count, error? }。名前は裏で引くので、待たずに戻る
	portus::Json sample();

	//名前の分からない番号を 30 件まで、間を空けて引く。{ resolved, notFound, errors }
	portus::Json resolve_names();
	void resolve_names_in_background();

	//裏で引いているのを待つ。App の停止の印を立ててから呼ぶ
	void stop() { resolver_.stop(); }

private:
	struct Sample {
		const char* source = "none";
		PlayedGames played;
		std::optional<std::string> api_error = std::nullopt;		//Web API に断られ、手元の記録で済ませたときの理由
	};
	[[nodiscard]] Sample read_games() const;

	const CollectorDeps deps_;
	runtime::PeriodicTask resolver_;		//頼まれたときに 1 回だけ動く
};

}
