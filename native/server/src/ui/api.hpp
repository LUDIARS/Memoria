// Domain: web-frontend
#pragma once
//画面から API の処理を呼ぶ口。同じ関数を、このプロセスの中で直に呼ぶ (自分へ HTTP で聞かない)。
//画面から押しても、ほかのサービスが API を呼んでも、確かめ方・DB に書く行・積む仕事が同じになる
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <portus/http.hpp>
#include <portus/log.hpp>

#include "http/route_table.hpp"

namespace memoria::server::ui {

//API が断った (400 以上)。message は本文の "error"
class Refused : public std::runtime_error {
public:
	Refused(int status, const std::string& message) : std::runtime_error(message), status_(status) {}
	[[nodiscard]] int status() const { return status_; }

private:
	int status_;
};

struct ApiBody {
	std::string text;
	std::string content_type;
};

class Api {
public:
	//API の失敗を「エラー」の一覧に残す口
	using RecordFailure = std::function<void(const std::string& method, std::string_view path, int status, const portus::Logger& log)>;

	//routes は画面の経路を足す前の、API の全部の表
	Api(http::Routes routes, RecordFailure record_failure);

	//address は "/api/bookmarks?limit=50" の形。だれからの要求かの判定 (同じ端末・鍵) には、画面への要求 from をそのまま使う
	[[nodiscard]] portus::Reply call(const portus::RequestContext& from, const std::string& method, const std::string& address, std::optional<ApiBody> body = {}) const;

private:
	portus::Router router_;
	RecordFailure record_failure_;
};

//400 以上なら Refused。JSON でない本文は null
[[nodiscard]] portus::Json accepted_json(const portus::Reply& reply);

}
