// Domain: feed-ingestion
#pragma once
//検索エンジンの結果のページを、LLM を通さずに読む (server/dig-serp.ts)。頼んでから数秒で、画面に何かを出すため
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "config.hpp"
#include "net/patience.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::dig {

//検索ページの出所。見比べのときだけ、環境変数で偽の相手へ向ける
struct SearchSites {
	std::string duckduckgo;
	std::string bing;
};
[[nodiscard]] SearchSites search_sites(const EnvLookup& env);

//{ engine, results: [{ title, url, snippet, domain }], fetched_at }。片方で取れなければもう片方を試し、どちらも駄目なら null。
//本体が終わるための打ち切りは runtime::Stopped
[[nodiscard]] portus::Json search_web(const std::string& query, std::string_view engine, const SearchSites& sites, const net::CancelFlag& cancel, const net::PublicNetwork& network = {});

//結果のページから読む。10 件まで
[[nodiscard]] portus::Json read_duckduckgo(std::string_view html);
[[nodiscard]] portus::Json read_bing(std::string_view html);

}
