#pragma once
//GitHub の、ある人のコミットの一覧 (server/diary.ts の fetchGithubRange)
#include <cstddef>
#include <string>
#include <vector>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::github {

//GitHub の API の置き場所。MEMORIA_GITHUB_API_BASE が無ければ本物 (見比べの偽の相手や、社内の GitHub のため)
[[nodiscard]] std::string api_base(const EnvLookup& env);

struct CommitQuery {
	std::string api_base;
	std::string token;				//空なら付けない
	std::string user;
	std::vector<std::string> repos;	//"owner/name"
	std::string since;				//ISO の時刻
	std::string until;
	runtime::StopFlag stop;
};

struct Commit {
	std::string repo;
	std::string sha;				//先頭の 7 文字
	std::string message;			//1 行目の 200 文字まで
	std::string author;
	std::string created_at;
	std::string url;
};

//リポごとに新しい 100 件まで。読めないリポは飛ばし、通信の失敗と時間切れは例外にする
[[nodiscard]] std::vector<Commit> user_commits(const CommitQuery& query);

struct RepoCommits {
	std::string repo;
	std::size_t count = 0;
	std::vector<Commit> samples;	//先頭の 3 件
};

//コミットの多い順
[[nodiscard]] std::vector<RepoCommits> by_repo(const std::vector<Commit>& commits);

}
