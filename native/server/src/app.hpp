#pragma once
//本体を組み立てる: DB・経路の表・層
#include <atomic>
#include <memory>
#include <string>

#include <portus/http.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "error_log/store.hpp"
#include "jobs/queues.hpp"
#include "jobs/requests.hpp"
#include "llm/runner.hpp"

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

private:
	[[nodiscard]] std::vector<portus::RouteDef> route_table();

	ServerConfig config_;
	std::string version_;
	portus::Logger log_;
	db::SharedDatabase database_;
	error_log::Store error_log_;
	const std::shared_ptr<std::atomic<bool>> is_stopping_ = std::make_shared<std::atomic<bool>>(false);
	llm::Runner llm_;
	jobs::Queues queues_;			//仕事が上のものを使うので、最初に破棄されるよう最後のほうに置く
	jobs::Requests requests_;
};

}
