// Domain: service-runtime
#pragma once
//答えと続きの届け先。HTTP の要求は 1 度だけ答え、画面の WebSocket には続きも送る
#include <cstddef>
#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <variant>

#include <portus/chain_host.hpp>
#include <portus/chain_json.hpp>
#include <portus/ws.hpp>

namespace memoria::server::chains {

using HttpAnswer = std::promise<portus::ChainHttpAnswer>;

//画面の接続 1 本
struct Screen {
	std::shared_ptr<portus::WebSocket> socket;
	std::string subject;
	std::set<std::uint32_t> waiting = {};	//答えか続きを待っている要求の番号
};

//Thread-safety: not thread-safe。台帳の糸だけが使う
class Connections {
public:
	//番号は使い回さない
	std::uint64_t add_http(HttpAnswer answer);
	void add_screen(std::uint64_t id, Screen screen) { all_.insert_or_assign(id, std::move(screen)); }
	void remove(std::uint64_t id) { all_.erase(id); }
	void clear() { all_.clear(); }

	[[nodiscard]] std::size_t http_count() const;
	[[nodiscard]] Screen* screen(std::uint64_t id);

	void deliver(const portus::ChainOutgoing& frame);
	//HTTP の要求に、封筒でない答えを返す
	void answer(std::uint64_t id, portus::ChainHttpAnswer answer);
	//続きを送り終えた番号を、もう一度使えるようにする
	void release(const portus::ChainDestination& destination);

private:
	std::map<std::uint64_t, std::variant<HttpAnswer, Screen>> all_;
	std::uint64_t next_http_ = 1;		//奇数。画面の番号 (ledger.cpp) は偶数
};

}
