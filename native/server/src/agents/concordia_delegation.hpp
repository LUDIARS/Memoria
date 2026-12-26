// Domain: ai-hub
#pragma once
//委託の契約を、サービスどうしの接続 (Celeritas) で Concordia へ運ぶ
#include <memory>
#include <string>

#include <celeritas/chain_client.hpp>
#include <celeritas/node.hpp>

#include "agents/delegation.hpp"
#include "service_link/link.hpp"

namespace memoria::server::agents {

//Thread-safety: thread-safe。link は、これより長く生かす
class ConcordiaDelegation : public DelegationApi {
public:
	//local_name は同じ PC での名前で、試験だけが替える
	ConcordiaDelegation(service_link::ServiceLink& link, std::string url, std::string local_name = "");

	[[nodiscard]] DelegationAnswer submit(const Submission& submission) override;
	[[nodiscard]] DelegationAnswer withdraw(const std::string& id) override;
	[[nodiscard]] std::uint64_t watch(const std::string& id, DelegationWatcher watcher) override;
	void forget(std::uint64_t watch) override;
	void stop() override;

private:
	[[nodiscard]] DelegationAnswer ask(std::uint16_t operation, const portus::Json& params);
	[[nodiscard]] celeritas::Answer ask_once(std::uint16_t operation, const portus::Json& params, bool& has_token);

	service_link::ServiceLink& link_;
	const celeritas::Peer concordia_;
	celeritas::ChainClient chains_;
};

}
