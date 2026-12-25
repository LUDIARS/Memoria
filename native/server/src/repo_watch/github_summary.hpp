// Domain: concordia-integration
#pragma once
//一覧に出す、リポの今の様子を GitHub から取る (server/lib/repo-watch.ts)
#include <string>

#include <portus/json.hpp>

#include "github/api_client.hpp"

namespace memoria::server::repo_watch {

struct Summary {
	bool is_found = false;		//リポを読めた。読めなければ、columns は fetch_error だけ
	portus::Json columns = portus::Json::object();		//repo_watch の列。無いものは null
	portus::Json items = portus::Json::array();			//開いている PR と Issue (50 件ずつまで)。新しい順
};

//失敗は例外にせず columns の fetch_error に入れる (取れた所までは返す)。停止だけが runtime::Stopped
[[nodiscard]] Summary fetch_summary(const github::ApiClient& client, const std::string& slug);

//{ items, error }。branch が空なら GitHub の既定の枝
[[nodiscard]] portus::Json fetch_recent_commits(const github::ApiClient& client, const std::string& slug, const std::string& branch, double limit);

}
