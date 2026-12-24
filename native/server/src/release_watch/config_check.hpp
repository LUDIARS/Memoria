// Domain: release-watch
#pragma once
//更新の監視の設定と、保存した一覧の形を確かめる
#include <optional>

#include <portus/json.hpp>

namespace memoria::server::release_watch {

inline constexpr int kDefaultsVersion = 1;		//始めから入れておく相手の一覧の版

struct CheckedConfig {
	portus::Json config;		//前後の空白を除き、知らない項目を落としたもの。issues が空のときだけ使う
	portus::Json issues;		//[{ code, path, message, … }]
};

[[nodiscard]] CheckedConfig check_config(const portus::Json& written);

//保存した一覧。知らない項目を落とす。形が違えば nullopt
[[nodiscard]] std::optional<portus::Json> check_digest(const portus::Json& stored);

}
