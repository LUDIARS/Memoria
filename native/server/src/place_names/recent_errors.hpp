// Domain: location-and-presence
#pragma once
//場所の名前を調べる API の最近の失敗 (/api/locations/resolve-debug で見る)
#include <deque>
#include <mutex>
#include <string_view>
#include <utility>

#include <portus/json.hpp>
#include <portus/log.hpp>

namespace memoria::server::place_names {

//Thread-safety: thread-safe
class RecentErrors {
public:
	explicit RecentErrors(portus::Logger log) : log_(std::move(log)) {}

	//details は、鍵を伏せてから渡す。画面にもログにも出る
	void add(std::string_view api, const portus::Json& details);
	//{ recent_errors: [{ ts, api, … }] }。新しい順
	[[nodiscard]] portus::Json list() const;

private:
	const portus::Logger log_;
	mutable std::mutex mutex_;
	std::deque<portus::Json> entries_;
};

}
