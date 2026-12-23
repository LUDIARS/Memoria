#pragma once
//ふるさと納税 (Node 版ではユーザーアプリの 1 つ)。画面か API が最初に使われたときに、表を作り、到着の見張りを始める
#include <filesystem>
#include <functional>
#include <mutex>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "furusato/arrival_notice.hpp"
#include "http/route_table.hpp"
#include "llm/runner.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::furusato {

struct GiftAppDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	std::filesystem::path ui_dir;			//画面のファイル (index.html と app.js)
	Announce announce;						//空なら、届ける先がまだ無い
	std::function<void(db::Database& db, double amount_yen)> record_donation;		//寄付を 1 つ足したときに、傾向へ残す
	portus::Logger log;
};

class GiftApp {
public:
	explicit GiftApp(GiftAppDeps deps);

	[[nodiscard]] http::Routes routes();
	//1 度でも使われたか
	[[nodiscard]] bool is_open() const;
	void stop() { arrival_watch_.stop(); }

private:
	//何度呼んでもよい
	void open();

	const GiftAppDeps deps_;
	mutable std::mutex mutex_;
	bool is_open_ = false;
	runtime::PeriodicTask arrival_watch_;
};

}
