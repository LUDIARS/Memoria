// Domain: http-api
#pragma once
//頼んだ側が、答えを受け取れずに同じ要求を出し直したことを見分ける
#include <cstddef>
#include <deque>
#include <mutex>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::http {

inline constexpr std::size_t kMaxRetryKey = 128;

//英数字と . _ : - の 1〜128 文字
[[nodiscard]] bool is_retry_key(const portus::Json& value);

//受け取った要求の鍵。新しい順に limit 個まで覚え、再起動で忘れる。どのスレッドから呼んでもよい
class SeenRequests {
public:
	explicit SeenRequests(std::size_t limit) : limit_(limit) {}

	//初めてなら覚えて true
	[[nodiscard]] bool add(const std::string& id);
	//済まなかったので、出し直しを受け付ける
	void forget(const std::string& id);

private:
	const std::size_t limit_;
	std::mutex mutex_;
	std::deque<std::string> ids_;
};

}
