// Domain: service-link
//設定の読み取りと、本物の接続 (同じ PC の共有メモリ) での委託。相手は、その場で作って捨てる鍵で立てた偽の Cernere と偽の Concordia
#include "service_link/link.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <celeritas/chain_service.hpp>
#include <portus/cbor.hpp>
#include <portus/crypto.hpp>
#include <portus/service_session.hpp>
#include <portus/tls_mutual.hpp>
#include <portus/util.hpp>

#include "agents/concordia_delegation.hpp"
#include "agents/routes.hpp"
#include "chain_bench.hpp"
#include "service_link/link_config.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

//使い捨ての Ed25519 の鍵
class ThrowawayKey {
public:
	ThrowawayKey() : key_(EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), EVP_PKEY_free) {
		if (!key_) throw std::runtime_error("no key for the test");
	}
	[[nodiscard]] std::string pem() const {
		const std::unique_ptr<BIO, decltype(&BIO_free)> bio(BIO_new(BIO_s_mem()), BIO_free);
		PEM_write_bio_PrivateKey(bio.get(), key_.get(), nullptr, nullptr, 0, nullptr, nullptr);
		std::string out(static_cast<std::size_t>(BIO_pending(bio.get())), '\0');
		std::size_t length = 0;
		if (BIO_read_ex(bio.get(), out.data(), out.size(), &length) != 1 || length != out.size()) throw std::runtime_error("cannot write the test key");
		return out;
	}
	[[nodiscard]] celeritas::Identity identity() const { return { .certificate_pem = portus::tls_self_signed(pem()), .private_key_pem = pem() }; }
	[[nodiscard]] std::string fingerprint() const { return portus::tls_key_sha256(identity().certificate_pem).value(); }
	[[nodiscard]] std::string public_key() const {
		std::string out(32, '\0');
		std::size_t length = out.size();
		EVP_PKEY_get_raw_public_key(key_.get(), reinterpret_cast<unsigned char*>(out.data()), &length);		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の口の型 (§C2.5)
		return out;
	}
	//PASETO v4.public
	[[nodiscard]] std::string sign(const std::string& message) const {
		const std::string header = "v4.public.";
		const std::string signed_text = le64(4) + piece(header) + piece(message) + piece("") + piece("");
		const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
		std::string signature(64, '\0');
		std::size_t length = signature.size();
		if (EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key_.get()) != 1
			|| EVP_DigestSign(context.get(), reinterpret_cast<unsigned char*>(signature.data()), &length,		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の口の型 (§C2.5)
				   reinterpret_cast<const unsigned char*>(signed_text.data()), signed_text.size()) != 1) {		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): OpenSSL の口の型 (§C2.5)
			throw std::runtime_error("cannot sign in the test");
		}
		return header + portus::base64url_encode(message + signature);
	}

private:
	static std::string le64(std::uint64_t value) {
		std::string out;
		for (int i = 0; i < 8; ++i, value >>= 8) out.push_back(static_cast<char>(value & 0xFF));
		return out;
	}
	static std::string piece(const std::string& text) { return le64(text.size()) + text; }

	std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key_;
};

std::string unique_name(const std::string& service) {
	static const std::string run = ThrowawayKey().fingerprint().substr(0, 12);
	static std::atomic<int> count{ 0 };
	return service + "-" + run + "-" + std::to_string(++count);
}

std::string encoded(const Json& body) {
	return portus::cbor_encode(body).bytes.value();
}

std::unique_ptr<celeritas::Node> opened(celeritas::NodeOptions options) {
	auto started = celeritas::Node::start(std::move(options));
	if (!started.node) throw std::runtime_error("test node: " + started.detail);
	return std::move(started.node);
}

//Memoria が Concordia を呼んでよい、という一覧だけを配る Cernere
class FakeCernere {
public:
	FakeCernere(const std::string& memoria_key, const std::string& concordia_key) : memoria_key_(memoria_key), concordia_key_(concordia_key) {
		celeritas::NodeOptions options;
		options.service = "cernere";
		options.local_name = local_name;
		options.identity = key_.identity();
		options.peer_check = [this](const celeritas::PeerKey& key) { return key.sha256 == memoria_key_ ? std::optional<std::string>("memoria") : std::nullopt; };
		options.verify = [](const celeritas::Credentials& credentials) -> std::optional<celeritas::Caller> {
			const bool is_opening = credentials.operation == static_cast<std::uint16_t>(portus::ServiceLinkOperation::open_session);
			if (credentials.service_auth != (is_opening ? "memoria-client:throwaway" : "own-token")) return std::nullopt;
			return celeritas::Caller{ .service = credentials.connected_service };
		};
		add(options, portus::ServiceLinkOperation::open_session, [this](const Json&) {
			return Json::object({ { "session", "s1" }, { "token", "own-token" }, { "expiresInMs", 900000 }, { "register", view() } });
		});
		add(options, portus::ServiceLinkOperation::issue_service_auth, [this](const Json& params) {
			return Json::object({ { "token", token(params.at("audience").as_string()) }, { "expiresInMs", 900000 } });
		});
		add(options, portus::ServiceLinkOperation::wait_register, [](const Json&) {
			std::this_thread::sleep_for(std::chrono::milliseconds(200));
			return Json::object();
		});
		node_ = opened(std::move(options));
	}
	~FakeCernere() { node_->stop(); }
	FakeCernere(const FakeCernere&) = delete;
	FakeCernere& operator=(const FakeCernere&) = delete;

	[[nodiscard]] std::string fingerprint() const { return key_.fingerprint(); }

	const std::string local_name = unique_name("cernere");

private:
	template <class Answer>
	static void add(celeritas::NodeOptions& options, portus::ServiceLinkOperation operation, Answer answer) {
		options.operations.push_back({ .number = static_cast<std::uint16_t>(operation),
			.contract_versions = { portus::kServiceLinkVersion },
			.errors = { .version_unsupported = 0x0501, .unauthenticated = 0x0502, .busy = 0x0506, .unavailable = 0x0507 },
			.handle = [answer](celeritas::Request&& request, const celeritas::Reply& reply) { reply.finish(encoded(answer(request.params))); } });
	}
	[[nodiscard]] std::string token(const std::string& audience) const {
		const std::int64_t now = portus::now_ms();
		return signer_.sign(Json::object({ { "kind", "service" }, { "sub", "memoria" }, { "aud", audience }, { "cnf", Json::object({ { "spki", memoria_key_ } }) },
			{ "gen", 1 }, { "iat", portus::iso_time(now) }, { "exp", portus::iso_time(now + 900000) } }).dump());
	}
	[[nodiscard]] Json view() const {
		return Json::object({ { "revision", "1" },
			{ "signingKeys", Json::array({ Json::object({ { "kid", "v1" }, { "publicKey", portus::base64_encode(signer_.public_key()) } }) }) },
			{ "peers", Json::array({ Json::object({ { "service", "concordia" }, { "keys", Json::array({ concordia_key_ }) }, { "generation", 1 }, { "inbound", false }, { "outbound", true }, { "scopes", Json::array() } }) }) } });
	}

	const ThrowawayKey key_;
	const ThrowawayKey signer_;
	const std::string memoria_key_;
	const std::string concordia_key_;
	std::unique_ptr<celeritas::Node> node_;
};

constexpr celeritas::ContractErrors kErrors{ .version_unsupported = 0x0c01, .unauthenticated = 0x0c02, .busy = 0x0c05, .unavailable = 0x0c06 };

//委託を 1 つだけ受ける Concordia。見守りは、AIFormat のチェーンの部品で本物と同じ形に返す
class FakeConcordia {
public:
	explicit FakeConcordia(std::string memoria_key) {
		celeritas::NodeOptions options;
		options.service = "concordia";
		options.local_name = local_name;
		options.identity = key.identity();
		options.peer_check = [memoria_key = std::move(memoria_key)](const celeritas::PeerKey& peer) { return peer.sha256 == memoria_key ? std::optional<std::string>("memoria") : std::nullopt; };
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
		chains_ = std::make_unique<celeritas::ChainService>(celeritas::ChainServiceOptions{});
		for (celeritas::Operation& operation : chains_->operations({ entrance })) options.operations.push_back(std::move(operation));
		node_ = opened(std::move(options));
	}
	~FakeConcordia() {
		node_->stop();
		chains_->stop();
	}
	FakeConcordia(const FakeConcordia&) = delete;
	FakeConcordia& operator=(const FakeConcordia&) = delete;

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

	std::recursive_mutex mutex_;
	std::string state_ = "awaiting-approval";
	std::string summary_;
	std::optional<portus::ChainKey> watched_;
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

	service_link::LinkConfig link_config() const {
		return { .private_key_pem = key.pem(), .cernere_keys = { cernere.fingerprint() }, .cernere_url = "", .client_id = "memoria-client", .client_secret = "throwaway", .concordia_url = "" };
	}

	const ThrowawayKey key;
	FakeConcordia concordia{ key.fingerprint() };
	FakeCernere cernere{ key.fingerprint(), concordia.key.fingerprint() };
	service_link::ServiceLink link{ link_config(), {}, cernere.local_name };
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

TEST(service_link_withdraw, "サービス間の接続: 止める口から、委託を取り下げる") {
	Desk desk;
	CHECK_EQ(desk.call("POST", "/api/tasks/7/agent-run", R"({"project_id":1})").status, 201);
	CHECK(ChainBench::eventually([&] { return desk.concordia.is_watched(); }));
	CHECK(Json::parse(desk.call("POST", "/api/agent-runs/1/cancel").body).at("ok").as_bool());
	CHECK(ChainBench::eventually([&] { return desk.text("SELECT status FROM agent_runs") == "cancelled"; }));
	CHECK(!Json::parse(desk.call("POST", "/api/agent-runs/1/cancel").body).at("ok").as_bool());
}
