// Domain: concordia-integration
#pragma once
//一覧に出す、リポの今の様子を GitHub から取る (server/lib/repo-watch.ts)
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "github/api_client.hpp"

namespace memoria::server::repo_watch {

struct Summary {
	bool is_found = false;		//リポを読めた。読めなければ、columns は fetch_error だけ
	bool is_rate_limited = false;		//GitHub の利用の制限に当たった。続けて聞いても断られる
	portus::Json columns = portus::Json::object();		//repo_watch の列。取れなかったものは入れない (前の値を残す)
	portus::Json items = portus::Json::array();			//開いている PR と Issue (50 件ずつまで)。新しい順
	std::vector<std::string> kinds = {};				//items に入れた種類 ("pr" "issue")。無い種類は、前のものを残す
};

//リポを読んでから、最後のコミット・PR・Issue・CI を並べて聞く。step の下に、聞いたものの単位を足す。
//失敗は例外にせず columns の fetch_error に入れる (取れた所までは返す)。停止だけが runtime::Stopped
[[nodiscard]] Summary fetch_summary(github::ApiClient client, const std::string& slug, chains::Step& step);

//{ items, error }。branch が空なら GitHub の既定の枝
[[nodiscard]] portus::Json fetch_recent_commits(const github::ApiClient& client, const std::string& slug, const std::string& branch, double limit);

}
