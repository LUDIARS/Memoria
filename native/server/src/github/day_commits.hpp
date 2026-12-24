// Domain: github-access
#pragma once
//GitHub の、ある人のある日のコミット (server/diary.ts の fetchGithubActivity)
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::github {

struct DayQuery {
	std::string api_base;
	std::string token;					//空なら付けない
	std::string user;
	std::vector<std::string> repos;		//空なら、GitHub の全体から探す (鍵が要る)
	std::string date;					//"2026-01-02"。UTC の 1 日
	runtime::StopFlag stop;
};

//日記に残す形: { commits, errors?, fetched_at }。読めないリポは errors に書いて続け、通信に失敗したら { error } だけ。
//停止は runtime::Stopped
[[nodiscard]] portus::Json day_commits(const DayQuery& query);

}
