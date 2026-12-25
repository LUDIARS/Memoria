// Domain: line-integration
#pragma once
//LINE の会話から頼む Memoria の操作 (server/line-relay/actions.ts)。中身はそれぞれの領域が持ち、app.cpp が渡す
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace memoria::server::line_relay {

//出来事が届いた時刻と、相手 (Actio) を待ってよい終わり
struct Moment {
	std::int64_t now_ms = 0;
	std::int64_t until_ms = 0;
};

//失敗は std::exception
struct Actions {
	//タスクを 1 件足し、足したタスクの題名を返す。request_key は確認待ちの番号 (Actio が重ねて作らないための印)
	std::function<std::string(const std::string& title, const std::string& request_key, const Moment& at)> create_task;
	//今日が締切か、期限の切れた、済んでいないタスクの題名。期限の近い順
	std::function<std::vector<std::string>(const Moment& at)> list_today_tasks;
	//今日の日記のメモに 1 行足す
	std::function<void(const std::string& text, std::int64_t now_ms)> append_diary;
};

}
