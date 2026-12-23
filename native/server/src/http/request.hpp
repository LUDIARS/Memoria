#pragma once
//要求の中身を読む近道
#include <optional>
#include <string>
#include <string_view>

#include <portus/http.hpp>

namespace memoria::server::http {

//await c.req.json()。読めなければ nullopt
[[nodiscard]] std::optional<portus::Json> read_json(const portus::RequestContext& ctx);

//await c.req.json().catch(() => ({}))。オブジェクトでなければ空のオブジェクト
[[nodiscard]] portus::Json read_json_object(const portus::RequestContext& ctx);

//Number(c.req.param(name))。数でなければ NaN (どの行にも当たらない)
[[nodiscard]] double number_param(const portus::RequestContext& ctx, std::string_view name);
[[nodiscard]] std::string text_param(const portus::RequestContext& ctx, std::string_view name);

//Number(c.req.query(name) || fallback)。数でなければ NaN
[[nodiscard]] double number_query(const portus::RequestContext& ctx, std::string_view name, double fallback);
//c.req.query(name)。空文字列は無いものとして扱う
[[nodiscard]] std::optional<std::string> text_query(const portus::RequestContext& ctx, std::string_view name);

//Math.min / Math.max。どちらかが NaN なら NaN (std::min は NaN を消してしまう)
[[nodiscard]] double js_min(double a, double b);
[[nodiscard]] double js_max(double a, double b);

}
