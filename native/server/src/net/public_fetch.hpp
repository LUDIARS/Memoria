#pragma once
//利用者や外から来た URL の文字列 (HTML・フィード・JSON) を安全に取る (server/shared/public-fetch.ts)
//  転送は 5 回まで。転送のたびに行き先のアドレスを調べ直す。応答の大きさと、全体に掛ける時間に上限がある
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>

#include <portus/http_message.hpp>

#include "net/patience.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::net {

struct PublicFetchOptions {
	std::chrono::milliseconds timeout{ 30'000 };		//転送を含めた全体
	std::size_t max_bytes = 4 * 1024 * 1024;
	std::optional<std::string> accept;
	std::optional<std::string> user_agent;
	portus::HeaderList extra_headers;		//別の出所へ転送されたら送らない (鍵が入っていることがある)
	CancelFlag cancel;
};

struct PublicText {
	std::string text;				//UTF-8 に直したもの
	std::string final_url;
	std::string content_type;
};

//失敗は FetchError か LookupError
[[nodiscard]] PublicText fetch_public_text(const std::string& url, const PublicFetchOptions& options = {}, const PublicNetwork& network = {});

}
