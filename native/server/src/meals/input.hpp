// Domain: environment-sensing
#pragma once
//食事の経路が受け取る値の読み方
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <portus/http.hpp>
#include <portus/json.hpp>

#include "db/shared_database.hpp"

namespace memoria::server::meals {

//body.calories。数か、数として読める文字列なら丸めた値。それ以外は nullopt
[[nodiscard]] std::optional<double> read_calories(const portus::Json& value);

//文字列で、日時として読めるときだけ
[[nodiscard]] std::optional<std::int64_t> read_time(const portus::Json& value);

//前後の空白を除いた文字列。空なら nullopt
[[nodiscard]] std::optional<std::string> non_empty(std::string_view text);

//本文の JSON。オブジェクトでも配列でもなければ nullopt
[[nodiscard]] std::optional<portus::Json> read_body(const portus::RequestContext& ctx);

//機能の入り切り。name は settings::privacy_view のキー
[[nodiscard]] bool is_on(db::Database& db, std::string_view name);

//{ "meal": meal }
[[nodiscard]] portus::Reply meal_reply(const portus::Json& meal, int status = 200);

}
