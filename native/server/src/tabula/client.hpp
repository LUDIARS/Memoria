// Domain: tabula-integration
#pragma once
//Tabula に文書を作る (server/tabula/client.ts)
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::tabula {

struct Document {
	std::string title;
	std::string kind = "doc";
	portus::Json tags = portus::Json::array();
	std::string source_kind;
	portus::Json source_ref;						//元になったものの番号や URL
	std::optional<std::string> bookmark_url;
	portus::Json elements = portus::Json::array();	//本文 [{ block_type, text, data }]
	std::optional<std::string> snapshot_html;
};

class Client {
public:
	Client(EnvLookup env, runtime::StopFlag stop) : env_(std::move(env)), stop_(std::move(stop)) {}

	//Tabula の返事 ({ note: { id, title }, url })。同じ中身なら、何度送っても 1 つの文書になる。
	//失敗は std::exception。返事が来るまで戻らないので、DB の鍵を持たずに呼ぶ
	[[nodiscard]] portus::Json import(const Document& document) const;

private:
	EnvLookup env_;
	runtime::StopFlag stop_;
};

}
