// Domain: service-link
#pragma once
//ほかのサービスとの接続の設定 (spec/interface/service-link.md「設定」)。MEMORIA_SERVICE_LINK=1 のときだけ開く
#include <optional>
#include <string>
#include <vector>

#include "config.hpp"

namespace memoria::server::service_link {

struct LinkConfig {
	std::string private_key_pem;			//秘匿値。Ed25519
	std::vector<std::string> cernere_keys;	//Cernere の公開鍵の指紋。鍵を替える間だけ 2 つ
	std::string cernere_url;				//空なら同じ PC だけを探す
	std::string client_id;
	std::string client_secret;				//秘匿値
	std::string concordia_url;				//空なら同じ PC だけを探す
};

//閉じているなら空。足りないか形が違えば std::runtime_error (秘密の値は文に入れない)
[[nodiscard]] std::optional<LinkConfig> read_link_config(const EnvLookup& env);

//置いてある秘密を、これから起こす CLI などへ渡さないように、自分の環境から消す。ほかの糸が動き出す前に呼ぶ
void forget_link_secrets();

}
