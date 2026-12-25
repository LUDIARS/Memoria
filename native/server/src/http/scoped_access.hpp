// Domain: http-api
#pragma once
//鍵で守る経路の条件 (server/lib/scoped-access.ts)。同じ端末からの直接の要求は鍵なしで通し、中継を通ったものには鍵を求める
#include <optional>
#include <string>

#include "config.hpp"
#include "http/route_table.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::http {

enum class Scope {
	admin,		//設定・LINE・在宅。X-Memoria-Admin-Token = MEMORIA_ADMIN_TOKEN
	bookmark,	//ブックマークの取り込み。X-Memoria-Bookmark-Token = MEMORIA_BOOKMARK_TOKEN
};

[[nodiscard]] bool has_scoped_access(const RequestOrigin& request, const std::optional<std::string>& offered_token, Scope scope, const EnvLookup& env);

//この端末のブラウザに入れた拡張機能が、直接の loopback で、ブックマークの鍵を付けて送ってきた要求か
[[nodiscard]] bool is_extension_with_key(const portus::RequestContext& ctx, const EnvLookup& env);

//鍵が無くて断ったときの "error"。画面は、これを見て鍵を尋ねる
[[nodiscard]] std::string refusal_of(Scope scope);
//routes のすべてに条件を掛ける (r.use(path, requireScope(scope)) に当たる)。通らなければ 403。
//POST・PATCH・PUT は application/json だけを受ける (415)。パスが /resummarize で終わるものは本文が無いので除く
[[nodiscard]] Routes require_scope(Scope scope, const EnvLookup& env, Routes routes);

}
