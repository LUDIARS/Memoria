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
#include "config.hpp"
#include "db/shared_database.hpp"
#include "error_log/store.hpp"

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

	//裏の仕事と、外の返事待ちを打ち切る。HTTP サーバの close (ハンドラを待つ) より先に呼ぶ
	void stop();

private:
	[[nodiscard]] std::vector<portus::RouteDef> route_table();
	[[nodiscard]] bookmarks::BulkSaveDeps bulk_save_deps();
	//本文を読む前に断る応答。層を通らないので、見出しと失敗の記録をここで付ける
	[[nodiscard]] portus::Reply refuse_before_body(const std::string& method, std::string_view path, portus::Reply reply);

	ServerConfig config_;
	std::string version_;
	portus::Logger log_;
	db::SharedDatabase database_;
	error_log::Store error_log_;
	bookmarks::HtmlFiles html_files_;
	const std::shared_ptr<std::atomic<bool>> is_stopping_ = std::make_shared<std::atomic<bool>>(false);
	bookmarks::BackgroundSaver background_saver_;		//DB とファイルを使うので、それらより後に置く
};

}
