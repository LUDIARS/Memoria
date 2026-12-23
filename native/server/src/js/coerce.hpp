#pragma once
//要求の本文 (JSON) を、JavaScript と同じ決まりで文字列や数にする。Node 版の経路が String(x) や Number(x) に頼っている所で使う
#include <optional>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::js {

//String(value)。配列は "," で繋ぎ、オブジェクトは "[object Object]"
[[nodiscard]] std::string to_string(const portus::Json& value);

//Number(value)。数にならなければ NaN
[[nodiscard]] double to_number(const portus::Json& value);
//Number(body.x)。項目が無い (undefined) なら NaN。to_number(body.find("x")) の形で使う
[[nodiscard]] double to_number(const portus::Json* field);

//if (value) と同じ
[[nodiscard]] bool truthy(const portus::Json& value);

//String(value ?? '').trim()
[[nodiscard]] std::string trimmed(const portus::Json& value);

//typeof value === 'string' のときだけ、その文字列
[[nodiscard]] std::optional<std::string> string_only(const portus::Json& value);

}
