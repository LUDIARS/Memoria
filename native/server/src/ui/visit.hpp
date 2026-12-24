// Domain: web-frontend
#pragma once
//画面への 1 回の要求。番地とフォームを読み、API を呼び、画面を返す
#include <optional>
#include <string>
#include <string_view>

#include <portus/http.hpp>
#include <portus/json.hpp>

#include "ui/api.hpp"
#include "ui/form.hpp"
#include "ui/page.hpp"

namespace memoria::server::ui {

//確かめの画面が、その前に開いていた番地を持ち回る欄。確かめの画面そのものへは戻れない (GET の無い番地なので)
inline constexpr std::string_view kOpenedFromField = "opened_from";

class Visit {
public:
	Visit(const Api& api, const portus::RequestContext& ctx) : api_(api), ctx_(ctx) {}

	//経路の変数 ("/ui/dig/{id}" の id)。API の番地に入れるときは path_part を通す
	[[nodiscard]] std::string variable(std::string_view name) const { return ctx_.params.at(name).as_string(); }
	//クエリ。無ければ空
	[[nodiscard]] std::string query(std::string_view name) const { return ctx_.query_first(name).value_or(""); }
	//送られてきたフォーム。読めない形なら std::invalid_argument
	[[nodiscard]] const Form& form();

	//API を呼ぶ。断られたら Refused を投げるので、そのままにすれば理由の書かれた画面になる
	[[nodiscard]] portus::Json get(const std::string& address) const;
	//404 だけは nullopt
	[[nodiscard]] std::optional<portus::Json> find(const std::string& address) const;
	portus::Json send(const std::string& method, const std::string& address, const std::optional<portus::Json>& body = {}) const;
	//届いたフォームの本文 (ファイル付き) を、そのままの形で API へ渡す
	portus::Json forward(const std::string& method, const std::string& address) const;
	//応答をそのまま受け取る (ファイルの書き出しなど)
	[[nodiscard]] portus::Reply call(const std::string& method, const std::string& address, const std::optional<portus::Json>& body = {}) const;

	[[nodiscard]] portus::Reply show(const Page& page) const;
	//フォームを片付けたあと、address の画面へ移る。notice は画面の下に出るひと言 (空なら出さない)
	[[nodiscard]] portus::Reply go(const std::string& address, const std::string& notice = "") const;
	//押したときに開いていた画面へ戻る。分からなければ fallback へ
	[[nodiscard]] portus::Reply back(const std::string& fallback, const std::string& notice = "") const { return go(opened_from(fallback), notice); }
	//押したときに開いていた画面の番地
	[[nodiscard]] std::string opened_from(const std::string& fallback) const;

	[[nodiscard]] const portus::RequestContext& request() const { return ctx_; }

private:
	const Api& api_;
	const portus::RequestContext& ctx_;
	std::optional<Form> form_;
};

}
