// Domain: books
#pragma once
//書誌の相手への道 (server/books/sources/http.ts)。転送を追うのと、大きさ・時間の上限は Node 版と同じ
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::books {

struct Access {
	EnvLookup env;				//相手の置き場所は環境変数で変えられる (見比べの偽の相手のため)
	runtime::StopFlag stop;
	portus::Logger log;
};

//通信と読み取りの失敗は std::exception、本体が終わるための打ち切りは runtime::Stopped
[[nodiscard]] portus::Json fetch_json(const Access& access, const std::string& url);
[[nodiscard]] std::string fetch_xml(const Access& access, const std::string& url);

//1 つの相手の失敗で全体を止めないための包み。error は「ndl failed: HTTP 500 」のような文
template <class T>
struct Collected {
	std::vector<T> items;
	std::optional<std::string> error;
};

template <class T>
[[nodiscard]] Collected<T> collect(const portus::Logger& log, std::string_view label, const std::function<std::vector<T>()>& work) {
	try {
		return { work(), std::nullopt };
	} catch (const std::exception& error) {
		std::string message = std::string(label) + " failed: " + error.what();
		log.warn("[books] " + message);
		return { {}, std::move(message) };
	}
}

}
