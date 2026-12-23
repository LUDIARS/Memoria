#pragma once
//本体を組み立てる: DB・経路の表・層
#include <atomic>
#include <memory>
#include <string>
#include <string_view>

#include <portus/http.hpp>
#include <portus/log.hpp>

#include "bookmarks/background_saver.hpp"
#include "bookmarks/html_files.hpp"
#include "bookmarks/summary_jobs.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "domains/domain_jobs.hpp"
#include "error_log/store.hpp"
#include "jobs/queues.hpp"
#include "jobs/requests.hpp"
#include "llm/runner.hpp"
#include "locations/inbox.hpp"
#include "locations/live_feed.hpp"
#include "recommendations/runs.hpp"

namespace memoria::server {

class App {
public:
	//DB を開いてスキーマを今の形にする
	App(ServerConfig config, std::string version, portus::Logger log);
	~App();
	App(const App&) = delete;
	App& operator=(const App&) = delete;

	//HTTP サーバへ渡す設定。App より先に HTTP サーバを破棄すること (ハンドラが App を参照する)
	[[nodiscard]] portus::HttpServerOptions http_options();

	//裏の仕事と LLM の返事待ちを打ち切り、動いている仕事が終わるのを待つ。HTTP サーバの close (ハンドラを待つ) より先に呼ぶ
	void stop();

	///ws/locations に繋がっている相手へ、生きていることを知らせる。イベントループから 30 秒ごとに呼ぶ
	void ping_live_clients() { live_feed_.ping(); }

private:
	//前に終わったときに途中だった仕事を積み直す
	void resume_jobs();
	[[nodiscard]] std::vector<portus::RouteDef> route_table();
	[[nodiscard]] bookmarks::BulkSaveDeps bulk_save_deps();
	[[nodiscard]] bookmarks::SummaryDeps summary_deps() { return { database_, html_files_, llm_, queues_.summary }; }
	[[nodiscard]] domains::DomainDeps domain_deps() { return { database_, llm_, queues_.domain, is_stopping_ }; }
	//本文を読む前に断る応答。層を通らないので、見出しと失敗の記録をここで付ける
	[[nodiscard]] portus::Reply refuse_before_body(const std::string& method, std::string_view path, portus::Reply reply);

	ServerConfig config_;
	std::string version_;
	portus::Logger log_;
	db::SharedDatabase database_;
	error_log::Store error_log_;
	bookmarks::HtmlFiles html_files_;
	locations::LiveFeed live_feed_;
	locations::Inbox inbox_;		//位置はどこから届いても、ここへ渡す
	const std::shared_ptr<std::atomic<bool>> is_stopping_ = std::make_shared<std::atomic<bool>>(false);
	llm::Runner llm_;
	jobs::Queues queues_;			//仕事が上のものを使うので、最初に破棄されるよう最後のほうに置く
	jobs::Requests requests_;
	recommendations::Runs recommendation_runs_;
	bookmarks::BackgroundSaver background_saver_;		//DB・ファイル・待ち行列を使うので、それらより後に置く
};

}
