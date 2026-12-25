// Domain: http-api
#pragma once
//要求の中身を読む近道
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <portus/http.hpp>

namespace memoria::server::http {

//await c.req.json()。読めなければ nullopt
[[nodiscard]] std::optional<portus::Json> read_json(const portus::RequestContext& ctx);

//await c.req.json().catch(() => ({}))。オブジェクトでなければ空のオブジェクト
[[nodiscard]] portus::Json read_json_object(const portus::RequestContext& ctx);

//本文に ctx があり、同じ口をチェーンで始める要求か (chains/routes.hpp)
[[nodiscard]] bool asks_for_chain(const portus::RequestContext& ctx);
//チェーンで始められる経路の印 (RouteDef::meta)。チェーンは規定時間で答えるので、待つ経路の数 (waiting_limit.hpp) に入れない
inline constexpr const char* kChainMeta = "chain";

//Number(c.req.param(name))。数でなければ NaN (どの行にも当たらない)
[[nodiscard]] double number_param(const portus::RequestContext& ctx, std::string_view name);
[[nodiscard]] std::string text_param(const portus::RequestContext& ctx, std::string_view name);

//クエリの値が数として使えない。http::exceptions_to_500 が 400 にする
class BadQuery : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

//クエリの数。無いか空なら fallback、数でなければ BadQuery。
//limit と offset は 0 以上の整数だけを通し、limit は 10000 で止める (SQLite は負の LIMIT を「全部」と読む)
[[nodiscard]] double number_query(const portus::RequestContext& ctx, std::string_view name, double fallback);
//number_query と同じ。0 も fallback になる
[[nodiscard]] double number_query_or(const portus::RequestContext& ctx, std::string_view name, double fallback);
//「直近何日か」(days)。1970 年より前へ出ないように、前後 20000 日で止める
[[nodiscard]] double days_query(const portus::RequestContext& ctx, double fallback);
//同じものを、チェーンの本文から読む。数でなければ fallback
[[nodiscard]] double days_param(const portus::Json& params, double fallback);
//c.req.query(name)。空文字列は無いものとして扱う
[[nodiscard]] std::optional<std::string> text_query(const portus::RequestContext& ctx, std::string_view name);
//"2026-01-02" の形か (日付として正しいかは見ない)
[[nodiscard]] bool looks_like_date(std::string_view text);
//"2026-01-02" の形のクエリ (日付として正しいかは見ない)。違う形なら nullopt
[[nodiscard]] std::optional<std::string> date_query(const portus::RequestContext& ctx, std::string_view name);

//Math.min / Math.max。どちらかが NaN なら NaN (std::min は NaN を消してしまう)
[[nodiscard]] double js_min(double a, double b);
[[nodiscard]] double js_max(double a, double b);

}
