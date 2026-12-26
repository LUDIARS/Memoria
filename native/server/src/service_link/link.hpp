// Domain: service-link
#pragma once
//ほかのサービスと呼び合うための入口 (Celeritas の Node)。受けるのは、同じ PC からの接続だけ
//  相手がだれかは、Cernere の登録の一覧で確かめる。一覧が届くまでは、Cernere のほかとはつながらない
//  Cernere につながらなくても始まり、つながるまで試し続ける
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <celeritas/node.hpp>
#include <portus/log.hpp>

#include "service_link/contract.hpp"
#include "service_link/link_config.hpp"

namespace memoria::server::service_link {

inline constexpr const char* kOwnService = "memoria";

//同じ PC での名前。空ならサービスの名前のまま。並べて動かす試験だけが替える
struct LocalNames {
	std::string own = {};
	std::string cernere = {};
};

//Thread-safety: thread-safe。受ける操作が使う物は、これより長く生かす
class ServiceLink {
public:
	//受ける操作を作る。相手の権限は、渡した HasScope で確かめる
	using MakeOperations = std::function<std::vector<celeritas::Operation>(const HasScope&)>;

	//始められなければ std::runtime_error (鍵の値は文に入れない)
	ServiceLink(LinkConfig config, const MakeOperations& operations, portus::Logger log, LocalNames names = {});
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

	//受けるのをやめ、動いている操作が戻るのを待ち、待っている要求をすべて手放す。重ねて呼んでよい
	void stop();

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

}
