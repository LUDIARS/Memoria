// Domain: web-frontend
#pragma once
//画面の経路を足す口。タブは add_<タブ>(Screens&) の中で、見る画面 (show) とフォームの受け口 (act) を足す
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

#include "http/route_table.hpp"
#include "ui/api.hpp"
#include "ui/late_answers.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui {

class Screens {
public:
	using Handler = std::function<portus::Reply(Visit&)>;

	//late があれば、時間のかかる答えを後から渡せる
	explicit Screens(std::shared_ptr<const Api> api, std::shared_ptr<LateAnswers> late = nullptr) : api_(std::move(api)), late_(std::move(late)) {}

	//GET。何も書き換えない
	void show(const std::string& path, Handler handler);
	//POST。隠し欄 "confirm" に文が入っていれば、先にその文で確かめる (parts の confirm_field)。
	//max_body_bytes は、ファイルを受けるときだけ書く (書かなければ 1 MiB)
	void act(const std::string& path, Handler handler, std::size_t max_body_bytes = 0);

	[[nodiscard]] http::Routes take() { return std::move(routes_); }

private:
	[[nodiscard]] portus::Handler handled(Handler handler, bool is_action) const;

	std::shared_ptr<const Api> api_;
	std::shared_ptr<LateAnswers> late_;
	http::Routes routes_;
};

}
