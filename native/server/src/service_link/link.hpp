// Domain: service-link
#pragma once
//ほかのサービスを呼ぶための入口 (Celeritas の Node)。Memoria は呼ぶだけで、待ち受けない
//  相手がだれかは、Cernere の登録の一覧で確かめる。一覧が届くまでは、Cernere のほかとはつながらない
//  Cernere につながらなくても始まり、つながるまで試し続ける
#include <memory>
#include <string>

#include <celeritas/node.hpp>
#include <portus/log.hpp>

#include "service_link/link_config.hpp"

namespace memoria::server::service_link {

inline constexpr const char* kOwnService = "memoria";

//Thread-safety: thread-safe
class ServiceLink {
public:
	//始められなければ std::runtime_error (鍵の値は文に入れない)。cernere_local_name は同じ PC での名前で、並べて動かす試験だけが替える
	ServiceLink(LinkConfig config, portus::Logger log, std::string cernere_local_name = "");
	~ServiceLink();
	ServiceLink(const ServiceLink&) = delete;
	ServiceLink& operator=(const ServiceLink&) = delete;

	//自分の公開鍵の指紋。Cernere に登録したものと見比べる
	[[nodiscard]] const std::string& key_sha256() const;
	[[nodiscard]] celeritas::Peer peer(const celeritas::PeerAddress& address) const;
	//service を呼ぶときの資格 (秘匿値)。取れなければ空。Cernere へ取りに行く間は待つ
	[[nodiscard]] std::string token_for(const std::string& service) const;
	//相手に断られた資格を捨てる。次の token_for が取り直す
	void forget_token(const std::string& service) const;

	//待っている要求をすべて手放す。重ねて呼んでよい
	void stop();

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

}
