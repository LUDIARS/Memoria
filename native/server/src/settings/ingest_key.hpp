// Domain: http-api
#pragma once
//端末や別のサービスが記録を送り込む口 (/api/locations/ingest など) の鍵 (server/lib/ingest-auth.ts)
#include <optional>
#include <string>
#include <string_view>

#include <portus/http.hpp>

#include "config.hpp"
#include "settings/store.hpp"

namespace memoria::server::settings {

struct IngestKey {
	std::string value;				//空なら鍵なし
	const char* source = "none";	//"settings" / "env" / "none"
};

//画面で作った鍵 → 環境変数 LOCATIONS_INGEST_KEY の順
[[nodiscard]] IngestKey ingest_key(const Values& values, const EnvLookup& env);

//鍵が合わなければ 401 の応答、通してよければ nullopt。鍵を決めていなければ誰でも通す (Node 版と同じ)。
//受ける形は X-Memoria-Ingest-Key・Bearer・Basic (OwnTracks) の 3 つ
[[nodiscard]] std::optional<portus::Reply> reject_ingest(const std::string& key, const portus::Headers& headers);

//先頭と末尾の 4 文字だけを見せる
[[nodiscard]] std::string mask_key(std::string_view key);

}
