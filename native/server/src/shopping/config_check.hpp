// Domain: shopping-search
#pragma once
//買い物の設定の形を確かめる。間違いの知らせ方は、Node 版の部品 (zod 4) と同じ形にする
#include <portus/json.hpp>

namespace memoria::server::shopping {

inline constexpr int kDefaultsVersion = 2;		//始めから入れておく店の一覧の版
inline constexpr std::size_t kMaxSources = 30;

struct CheckedConfig {
	portus::Json config;		//名前の前後の空白を除き、知らない項目を落としたもの。issues が空のときだけ使う
	portus::Json issues;		//[{ code, path, message, … }]
};

[[nodiscard]] CheckedConfig check_config(const portus::Json& written);

}
