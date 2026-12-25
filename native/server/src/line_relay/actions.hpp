// Domain: line-integration
#pragma once
//LINE の会話から頼む Memoria の操作 (server/line-relay/actions.ts)。中身はそれぞれの領域が持ち、app.cpp が渡す
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace memoria::server::line_relay {

//失敗は std::exception。どれも、LINE へ返事をする時間のうちに終わる (now_ms から数えて 4 秒まで。Concordia は 5 秒で諦める)
struct Actions {
	//タスクを 1 件足し、足したタスクの題名を返す。request_key は確認待ちの番号 (Actio が重ねて作らないための印)
	std::function<std::string(const std::string& title, const std::string& request_key, std::int64_t now_ms)> create_task;
	//今日が締切か、期限の切れた、済んでいないタスクの題名。期限の近い順
	std::function<std::vector<std::string>(std::int64_t now_ms)> list_today_tasks;
	//今日の日記のメモに 1 行足す
	std::function<void(const std::string& text, std::int64_t now_ms)> append_diary;
};

}
