// Domain: web-frontend
#pragma once
//画面の経路を足す口。タブは add_<タブ>(Screens&) の中で、見る画面 (show) とフォームの受け口 (act) を足す
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

#include "http/route_table.hpp"
#include "ui/api.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui {

class Screens {
public:
	using Handler = std::function<portus::Reply(Visit&)>;

	explicit Screens(std::shared_ptr<const Api> api) : api_(std::move(api)) {}

	//GET。何も書き換えない
	void show(const std::string& path, Handler handler);
	//POST。隠し欄 "confirm" に文が入っていれば、先にその文で確かめる (parts の confirm_field)。
	//max_body_bytes は、ファイルを受けるときだけ書く (書かなければ 1 MiB)
	void act(const std::string& path, Handler handler, std::size_t max_body_bytes = 0);

	[[nodiscard]] http::Routes take() { return std::move(routes_); }

private:
	std::shared_ptr<const Api> api_;
	http::Routes routes_;
};

}
