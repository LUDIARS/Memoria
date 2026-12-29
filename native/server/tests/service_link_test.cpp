// Domain: service-link
//設定の読み取りと、本物の接続 (同じ PC の経路) での委託。相手は、その場で作って捨てる鍵で立てた偽の Cernere と偽の Concordia
#include "service_link/link.hpp"

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <celeritas/chain_service.hpp>

#include "agents/concordia_delegation.hpp"
#include "agents/routes.hpp"
#include "chain_bench.hpp"
#include "service_bench.hpp"
#include "service_link/link_config.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr celeritas::ContractErrors kErrors{ .version_unsupported = 0x0c01, .unauthenticated = 0x0c02, .busy = 0x0c05, .unavailable = 0x0c06 };

//委託を 1 つだけ受ける Concordia。見守りは、AIFormat のチェーンの部品で本物と同じ形に返す
class FakeConcordia {
public:
	explicit FakeConcordia(std::string memoria_key) : memoria_key_(std::move(memoria_key)) { open(); }
	~FakeConcordia() { close(); }
	FakeConcordia(const FakeConcordia&) = delete;
	FakeConcordia& operator=(const FakeConcordia&) = delete;

	//見守りの途中で本体を替える。チェーンは残した記録から続く
	void restart() {
		close();
		open();
	}

	//委託の状態を替えて、見守っている相手へ知らせる
	void move_to(const std::string& state, const std::string& summary = "") {
		std::optional<portus::ChainKey> chain;
		{
			const std::lock_guard lock(mutex_);
			state_ = state;
			summary_ = summary;
			chain = watched_;
		}
		if (!chain) return;
		chains_->advance(*chain, [&](portus::ChainTree& tree, std::int64_t now) {
			portus::UnitSpec changed;
			changed.name = "changed";
			changed.key = state;
			changed.required = false;
			changed.start = true;
			const auto added = tree.add(chain->call, changed, now);
			(void)tree.finish(added.unit, now);
			(void)tree.set_data(Json::object({ { "delegation", view() } }), now);
			if (agents::outlook_of(state).is_over) (void)tree.finish(chain->call, now);
		});
	}
	[[nodiscard]] bool is_watched() {
		const std::lock_guard lock(mutex_);
		return watched_.has_value();
	}

	const ThrowawayKey key;
	const std::string local_name = unique_name("concordia");
	std::atomic<int> refusals = 0;		//資格を断る残りの回数
	Json submitted;

private:
	void open() {
		celeritas::NodeOptions options;
		options.service = "concordia";
		options.local_name = local_name;
		options.identity = key.identity();
		options.peer_check = [this](const celeritas::PeerKey& peer) { return peer.sha256 == memoria_key_ ? std::optional<std::string>("memoria") : std::nullopt; };
		options.verify = [this](const celeritas::Credentials& credentials) -> std::optional<celeritas::Caller> {
			if (credentials.service_auth.empty() || refusals.exchange(refusals > 0 ? refusals - 1 : 0) > 0) return std::nullopt;
			return celeritas::Caller{ .service = credentials.connected_service };
		};
		plain(options, agents::kSubmitDelegation, [this](const Json& params) {
			const std::lock_guard lock(mutex_);
			submitted = params;
			return Json::object({ { "delegation", view() }, { "created", true } });
		});
		plain(options, agents::kWithdrawDelegation, [this](const Json&) {
			move_to("withdrawn");
			return Json::object({ { "delegation", view() }, { "withdrawn", true } });
		});
		portus::ChainOperation declaration;
		declaration.operation = agents::kWatchDelegation;
		declaration.root_name = "delegation-watch";
		declaration.wait_ms = 100;
		declaration.timeout_ms = 86'400'000;
		declaration.cancellable = true;
		declaration.read_only = true;
		declaration.durable = true;
		celeritas::ChainEntrance entrance;
		entrance.declaration = declaration;
		entrance.errors = kErrors;
		entrance.begin = [this](const portus::ChainKey& chain, const celeritas::Request&) {
			{
				const std::lock_guard lock(mutex_);
				watched_ = chain;
			}
			chains_->advance(chain, [&](portus::ChainTree& tree, std::int64_t now) {
				(void)tree.start(chain.call, now);
				(void)tree.set_data(Json::object({ { "delegation", view() } }), now);
			});
		};
		celeritas::ChainServiceOptions chain_options;
		chain_options.save = [this](const portus::ChainRecord& record) {
			const std::lock_guard lock(mutex_);
			saved_ = record;
			return true;
		};
		chains_ = std::make_unique<celeritas::ChainService>(std::move(chain_options));
		for (celeritas::Operation& operation : chains_->operations({ entrance })) options.operations.push_back(std::move(operation));
		if (saved_ && !chains_->restore(*saved_, declaration, portus::ChainRestore::resume)) throw std::runtime_error("the watch cannot go on");
		node_ = opened(std::move(options));
	}
	void close() {
		node_->stop();
		chains_->stop();
	}
	template <class Answer>
	static void plain(celeritas::NodeOptions& options, std::uint16_t number, Answer answer) {
		options.operations.push_back({ .number = number, .contract_versions = { agents::kDelegationContract }, .errors = kErrors,
			.handle = [answer](celeritas::Request&& request, const celeritas::Reply& reply) { reply.finish(encoded(answer(request.params))); } });
	}
	[[nodiscard]] Json view() {
		const std::lock_guard lock(mutex_);
		return Json::object({ { "id", "d-1" }, { "state", state_ }, { "final", agents::outlook_of(state_).is_over }, { "reason", nullptr },
			{ "result", summary_.empty() ? Json() : Json::object({ { "summary", summary_ }, { "resultUrl", nullptr } }) } });
	}

	const std::string memoria_key_;
	std::recursive_mutex mutex_;
	std::string state_ = "awaiting-approval";
	std::string summary_;
	std::optional<portus::ChainKey> watched_;
	std::optional<portus::ChainRecord> saved_;
	std::unique_ptr<celeritas::ChainService> chains_;
	std::unique_ptr<celeritas::Node> node_;
};

//本物の口から、本物の接続で、偽の Concordia に頼む
struct Desk : ChainBench {
	Desk() : ChainBench({}, {}) {
		run("INSERT INTO app_settings (key, value) VALUES ('llm.task_runner', 'delegation')");
		run("INSERT INTO agent_projects (id, name, path) VALUES (1, 'Memoria', '/work/memoria')");
		serve(agents::routes({ .database = database, .runs = runs, .data_dir = dir.path(),
			.find_task = [](double id) { return Json::object({ { "id", id }, { "title", "作業" } }); }, .env = [](const char*) { return std::nullopt; }, .chains = chains }));
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		runs.stop();
		chains.join();
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	const ThrowawayKey key;
	FakeConcordia concordia{ key.fingerprint() };
	FakeCernere cernere{ key.fingerprint(), { peer_entry("concordia", concordia.key.fingerprint(), false, true) } };
	service_link::ServiceLink link{ test_link_config(key, cernere), [](const service_link::HasScope&) { return std::vector<celeritas::Operation>(); }, {}, { .own = unique_name("memoria"), .cernere = cernere.local_name } };
	agents::Runs runs{ { .database = database, .data_dir = dir.path(), .record = [](db::Database&, const activity::NewEvent&) {}, .env = [](const char*) { return std::nullopt; }, .stop = stop, .log = {},
		.delegation = std::make_unique<agents::ConcordiaDelegation>(link, "", concordia.local_name) } };
};

EnvLookup env_of(std::map<std::string, std::string> values) {
	return [values = std::move(values)](const char* name) -> std::optional<std::string> {
		const auto found = values.find(name);
		return found == values.end() ? std::nullopt : std::optional(found->second);
	};
}

}

TEST(service_link_config, "サービス間の接続: 設定しなければ閉じたままで、足りなければ始めない") {
	std::map<std::string, std::string> values{
		{ "MEMORIA_SERVICE_LINK", "1" }, { "MEMORIA_SERVICE_LINK_KEY", "a\\nb" }, { "MEMORIA_SERVICE_LINK_CERNERE_KEYS", std::string(64, 'a') + ", " + std::string(64, 'b') },
		{ "MEMORIA_CERNERE_CLIENT_ID", "id" }, { "MEMORIA_CERNERE_CLIENT_SECRET", "secret" },
	};
	CHECK(!service_link::read_link_config(env_of({})).has_value());
	const auto config = service_link::read_link_config(env_of(values));
	CHECK(config.has_value() && config->cernere_keys.size() == 2 && config->private_key_pem == "a\nb");
	for (const auto& [name, value] : values) {
		auto less = values;
		less.erase(name);
		if (name == "MEMORIA_SERVICE_LINK") CHECK(!service_link::read_link_config(env_of(less)).has_value());
		else CHECK_THROWS(service_link::read_link_config(env_of(less)));
	}
	for (const auto& [name, value] : { std::pair("MEMORIA_SERVICE_LINK", "yes"), std::pair("MEMORIA_SERVICE_LINK_CERNERE_KEYS", "AB"), std::pair("MEMORIA_SERVICE_LINK_CONCORDIA_URL", "ws://x") }) {
		auto wrong = values;
		wrong[name] = value;
		CHECK_THROWS(service_link::read_link_config(env_of(wrong)));
	}
}

TEST(service_link_delegation, "サービス間の接続: 委託を頼み、終わりが push で届いて、チェーンも succeeded になる") {
	Desk desk;
	desk.concordia.refusals = 1;		//初めの資格は断られ、取り直してやり直す
	(void)desk.begin("/api/tasks/7/agent-run", R"(,"project_id":1)");
	CHECK(ChainBench::eventually([&] { return desk.concordia.is_watched(); }));
	CHECK_STR(desk.concordia.submitted.at("project").as_string(), "Memoria");
	CHECK_STR(desk.concordia.submitted.at("title").as_string(), "作業");
	desk.concordia.move_to("running");
	CHECK(ChainBench::eventually([&] { return desk.text("SELECT status FROM agent_runs") == "running"; }));
	desk.concordia.move_to("done", "直した");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(envelope.at("data").at("run").at("summary").as_string(), "直した");
	CHECK_STR(desk.text("SELECT status || ':' || mode || ':' || concordia_session_id FROM agent_runs"), "done:delegation:d-1");
}

TEST(service_link_restart, "サービス間の接続: 見守りの途中で Concordia が起き直しても、続きを受け取って終わる") {
	Desk desk;
	(void)desk.begin("/api/tasks/7/agent-run", R"(,"project_id":1)");
	CHECK(ChainBench::eventually([&] { return desk.concordia.is_watched(); }));
	desk.concordia.restart();
	desk.concordia.move_to("done", "直した");
	CHECK_STR(state_of(desk.finish()), "succeeded");
	CHECK_STR(desk.text("SELECT status || ':' || concordia_session_id || ':' || COUNT(*) FROM agent_runs"), "done:d-1:1");
}

TEST(service_link_withdraw, "サービス間の接続: 止める口から、委託を取り下げる") {
	Desk desk;
	CHECK_EQ(desk.call("POST", "/api/tasks/7/agent-run", R"({"project_id":1})").status, 201);
	CHECK(ChainBench::eventually([&] { return desk.concordia.is_watched(); }));
	CHECK(Json::parse(desk.call("POST", "/api/agent-runs/1/cancel").body).at("ok").as_bool());
	CHECK(ChainBench::eventually([&] { return desk.text("SELECT status FROM agent_runs") == "cancelled"; }));
	CHECK(!Json::parse(desk.call("POST", "/api/agent-runs/1/cancel").body).at("ok").as_bool());
}
