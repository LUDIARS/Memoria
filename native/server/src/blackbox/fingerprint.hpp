// Domain: concordia-integration
#pragma once
//判断ルールの指紋 (Lapilli packages/blackbox の fingerprint.ts)。
//LLM は同じルールを語順や説明文だけ変えて何度も出してくるので、条件と出力の中身だけで同じものと見なす
#include <string>

#include <portus/json.hpp>

namespace memoria::server::blackbox {

//キーを並べ替え、配列の順は保った JSON 文字列。Node 版と 1 文字も違わないこと (DB に残っている指紋と照らすため)
std::string canonical_json(const portus::Json& value);

std::string rule_fingerprint(const portus::Json& when, const portus::Json& output);

}
