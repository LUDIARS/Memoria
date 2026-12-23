#pragma once
//本体を組み立てる: DB・経路の表・層
#include <string>

#include <portus/http.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "error_log/store.hpp"

namespace memoria::server {

class App {
public:
	//DB を開いてスキーマを今の形にする
	App(ServerConfig config, std::string version, portus::Logger log);
	App(const App&) = delete;
	App& operator=(const App&) = delete;

	//HTTP サーバへ渡す設定。App より先に HTTP サーバを破棄すること (ハンドラが App を参照する)
	[[nodiscard]] portus::HttpServerOptions http_options();

private:
	[[nodiscard]] std::vector<portus::RouteDef> route_table();

	ServerConfig config_;
	std::string version_;
	portus::Logger log_;
	db::SharedDatabase database_;
	error_log::Store error_log_;
};

}
