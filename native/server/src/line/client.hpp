// Domain: line-integration
#pragma once
//LINE の Messaging API で文を送る (server/line/client.ts)
#include <cstddef>
#include <string>
#include <vector>

#include "config.hpp"
#include "line/settings.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::line {

constexpr std::size_t kTextLimit = 5000;		//1 通の文の上限 (UTF-16 の単位)

//長い文を limit ごとに区切る。後ろ半分に改行があれば、そこで切る。5 通を超えた分は捨てる
[[nodiscard]] std::vector<std::string> split_text(const std::string& text, std::size_t limit = kTextLimit);

struct PushResult {
	bool is_ok = false;
	std::string reason;		//送れなかった理由。トークンも本文も入らない
};

struct Api {
	std::string base;			//環境変数 MEMORIA_LINE_API_BASE で変えられる (見比べの偽の相手のため)
	runtime::StopFlag stop;
};
[[nodiscard]] Api line_api(const EnvLookup& env, runtime::StopFlag stop);

//LINE が断ったら理由を返す。つながらなければ std::exception
[[nodiscard]] PushResult push_text(const Api& api, const Settings& settings, const std::string& text);

}
