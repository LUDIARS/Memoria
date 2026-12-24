// Domain: feed-ingestion
#pragma once
//フィードの XML を取る (server/rss/sources.ts)
#include <chrono>
#include <string>
#include <string_view>

#include "net/patience.hpp"
#include "net/public_hop.hpp"
#include "net/web_url.hpp"

namespace memoria::server::rss {

constexpr std::chrono::milliseconds kFeedTimeout{ 20'000 };

//転送は 5 回まで追い、そのたびに行き先のアドレスを調べ直す。文字コードは書かれていても見ずに、UTF-8 として読む。
//失敗は net::FetchError。cancel が立てば runtime::Stopped
[[nodiscard]] std::string fetch_feed(const std::string& url, std::chrono::milliseconds timeout, const net::CancelFlag& cancel, const net::PublicNetwork& network = {});

//いま名前を引いて、公開のアドレスだけが返るか
[[nodiscard]] bool is_fetchable(net::WebUrl url, const net::HostLookup& lookup = net::system_lookup);

//ホスト名から決める種別 ("google_trends"・"hatena"・"rss")
[[nodiscard]] const char* feed_kind(std::string_view url);

}
