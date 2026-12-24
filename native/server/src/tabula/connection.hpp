// Domain: tabula-integration
#pragma once
//文書のサービス Tabula の置き場所と、送る要求に付ける見出し (server/tabula/connection.ts)
#include <string>

#include <portus/http_message.hpp>

#include "config.hpp"
#include "net/web_url.hpp"

namespace memoria::server::tabula {

struct Connection {
	net::WebUrl base;			//パスは / で終わる
	net::WebUrl browser;		//画面で開くときの場所 (同じ端末の Tabula なら、Memoria 越しに開くので使わない)
	bool is_local = true;		//同じ端末の Tabula か、皆で使う Tabula か (MEMORIA_TABULA_MODE)
};

//サービスの一覧 (Excubitor) が環境変数で渡す。無い・形が違うなら std::runtime_error
[[nodiscard]] Connection find_connection(const EnvLookup& env);
[[nodiscard]] bool is_local_mode(const EnvLookup& env);

enum class Purpose { read, import };
//皆で使う Tabula には、目的ごとの鍵が要る。無ければ std::runtime_error
[[nodiscard]] portus::HeaderList request_headers(const Connection& connection, Purpose purpose, const EnvLookup& env);

//Memoria の画面の中で Tabula を開く場所。page が空なら一覧
[[nodiscard]] std::string local_browser_path(const std::string& page = {});

}
