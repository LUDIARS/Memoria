// Domain: service-link
//ほかのサービスが Memoria を呼ぶ操作を、本物の接続 (同じ PC の経路) で確かめる。Tabula は、受け取った数を数えるだけの偽物
#include "service_link/writings.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "memory_db.hpp"
#include "service_bench.hpp"
#include "runtime/temp_dir.hpp"
#include "service_link/link.hpp"
#include "service_link/notices.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;
using service_link::ErrorCode;
using service_link::OperationNumber;

namespace {

constexpr const char* kArticleKey = "11111111-1111-4111-8111-111111111111";

//Memoria を呼ぶサービス 1 つ。待ち受けない
class Caller {
public:
	Caller(std::string service, const std::string& memoria_key, const std::string& memoria_name) : service_(std::move(service)) {
		celeritas::NodeOptions options;
		options.service = service_;
		options.identity = key.identity();
		options.local = false;
		options.peer_check = [memoria_key](const celeritas::PeerKey& peer) { return peer.sha256 == memoria_key ? std::optional<std::string>("memoria") : std::nullopt; };
		node_ = opened(std::move(options));
		memoria_ = node_->peer({ .service = "memoria", .local_name = memoria_name });
	}
	~Caller() { node_->stop(); }
	Caller(const Caller&) = delete;
	Caller& operator=(const Caller&) = delete;

	//登録の一覧が Memoria に届くまでは、つながらない
	[[nodiscard]] celeritas::Answer call(const FakeCernere& cernere, OperationNumber number, const Json& params, const std::string& subject_auth = "") const {
		const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20);
		while (true) {
			celeritas::Answer answer = memoria_->call({ .operation = static_cast<std::uint16_t>(number), .contract_version = service_link::kContractVersion,
				.service_auth = cernere.token(service_, "memoria", key.fingerprint()), .subject_auth = subject_auth, .params = encoded(params) }, std::chrono::seconds(20));
			if (answer.body || answer.refused || std::chrono::steady_clock::now() > until) return answer;
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
		}
	}

	const ThrowawayKey key;

private:
	const std::string service_;
	std::unique_ptr<celeritas::Node> node_;
	std::optional<celeritas::Peer> memoria_;
};

struct Desk {
	Desk() = default;

	static db::Database filled() {
		db::Database db = memory_db();
		db::ensure_all_schemas(db);
		return db;
	}
	[[nodiscard]] std::string text(const char* sql) {
		return database.with([&](db::Database& db) { return scalar_text(db, sql); });
	}
	[[nodiscard]] celeritas::Answer ask(OperationNumber number, const Json& params) const { return concordia.call(cernere, number, params); }

	std::unique_ptr<chains::Ledger> open_ledger() const {
		auto out = std::make_unique<chains::Ledger>(dir.path(), portus::Logger{});
		out->declare(notifications::send_operation());
		out->start();
		return out;
	}

	const ThrowawayKey key;
	const std::string name = unique_name("memoria");
	Caller concordia{ "concordia", key.fingerprint(), name };
	Caller reader{ "genius", key.fingerprint(), name };
	FakeCernere cernere{ key.fingerprint(), {
		peer_entry("concordia", concordia.key.fingerprint(), true, false, { "diary:read", "diary:write", "note:write", "article:write", "notification:write" }),
		peer_entry("genius", reader.key.fingerprint(), true, false, { "diary:read" }),
	} };
	db::SharedDatabase database{ filled() };
	std::atomic<int> imported = 0;
	std::atomic<bool> is_tabula_away = false;
	tabula::TextNotes notes{ database, [this](const tabula::Document&) {
		if (is_tabula_away) throw std::runtime_error("Tabula import failed (HTTP 500)");
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		const std::string id = "n" + std::to_string(++imported);
		return Json::object({ { "note", Json::object({ { "id", id } }) }, { "url", "/tabula/" + id } });
	} };
	std::atomic<int> notified = 0;
	runtime::TempDir dir{ "memoria-service-writings" };
	std::unique_ptr<chains::Ledger> chains = open_ledger();
	service_link::ServiceLink link{ test_link_config(key, cernere), [this](const service_link::HasScope& has_scope) {
		std::vector<celeritas::Operation> operations = service_link::writing_operations({ .database = database, .notes = notes, .log = {} }, has_scope);
		operations.push_back(service_link::notice_operation({ .deliver = [this](const Json&, chains::Step*) {
			++notified;
			return Json::object({ { "sent", 2 }, { "revoked", 1 }, { "errors", Json::array() } });
		}, .chains = *chains, .log = {} }, has_scope));
		return operations;
	}, {}, { .own = name, .cernere = cernere.local_name } };
};

Json section(const std::string& markdown) {
	return Json::object({ { "date", "2026-12-26" }, { "source", "concordia-daily-goal" }, { "title", "今日の目標" }, { "markdown", markdown } });
}

bool is_refused(const celeritas::Answer& answer, ErrorCode code, bool is_retryable = false) {
	return answer.refused && answer.refused->code == static_cast<std::uint16_t>(code) && answer.refused->retryable == is_retryable;
}

}

TEST(service_writings_section, "ほかのサービスからの頼み: 日記の節を置き、送り直しても一つのまま読める") {
	Desk desk;
	const Json name = Json::object({ { "date", "2026-12-26" }, { "source", "concordia-daily-goal" } });
	CHECK(is_refused(desk.ask(OperationNumber::diary_section_read, name), ErrorCode::not_found));
	for (int i = 0; i < 2; ++i) CHECK_STR(desk.ask(OperationNumber::diary_section_put, section("- 済み")).body->at("markdown").as_string(), "- 済み");
	CHECK_STR(desk.text("SELECT COUNT(*) || title FROM diary_sections"), "1今日の目標");
	CHECK_STR(desk.ask(OperationNumber::diary_section_read, name).body->at("title").as_string(), "今日の目標");
}

TEST(service_writings_long, "ほかのサービスからの頼み: 分けて運ぶ長さの節も、同時に置いて、置いたとおりに読める") {
	Desk desk;
	std::vector<std::string> read_back(4);
	{
		std::vector<std::jthread> threads;
		for (std::size_t i = 0; i < read_back.size(); ++i) threads.emplace_back([&, i] {
			Json written = section(std::string(200 * 1024, static_cast<char>('a' + i)));
			written.set("source", "long-" + std::to_string(i));
			(void)desk.ask(OperationNumber::diary_section_put, written);
			read_back[i] = desk.ask(OperationNumber::diary_section_read, Json::object({ { "date", "2026-12-26" }, { "source", written.at("source") } })).body->at("markdown").as_string();
		});
	}
	for (std::size_t i = 0; i < read_back.size(); ++i) CHECK(read_back[i] == std::string(200 * 1024, static_cast<char>('a' + i)));
}

TEST(service_writings_note, "ほかのサービスからの頼み: 同じノートを続けて、または同時に頼んでも、Tabula の文書は一つ") {
	Desk desk;
	const Json note = Json::object({ { "external_id", "daily-goal:2026-12-26" }, { "title", "目標" }, { "markdown", "本文" }, { "source", "concordia" } });
	std::vector<celeritas::Answer> together(2);
	{
		std::vector<std::jthread> threads;
		for (celeritas::Answer& answer : together) threads.emplace_back([&] { answer = desk.ask(OperationNumber::note_import_text, note); });
	}
	const celeritas::Answer again = desk.ask(OperationNumber::note_import_text, note);
	CHECK_EQ(desk.imported.load(), 1);
	CHECK(together[0].body->at("created").as_bool() != together[1].body->at("created").as_bool());
	CHECK(!again.body->at("created").as_bool());
	together.push_back(again);
	for (const celeritas::Answer& answer : together) CHECK_STR(answer.body->at("note").at("id").as_string(), "n1");
}

TEST(service_writings_note_failed, "ほかのサービスからの頼み: Tabula が答えなければ、やり直してよいと断り、次の頼みで入る") {
	Desk desk;
	const Json note = Json::object({ { "external_id", "a" }, { "title", "目標" }, { "markdown", "本文" }, { "source", "concordia" } });
	desk.is_tabula_away = true;
	CHECK(is_refused(desk.ask(OperationNumber::note_import_text, note), ErrorCode::tabula_unavailable, true));
	desk.is_tabula_away = false;
	CHECK(desk.ask(OperationNumber::note_import_text, note).body->at("created").as_bool());
}

TEST(service_writings_article, "ほかのサービスからの頼み: 同じ鍵の記事は一つで、2 度目の中身では書き換えない") {
	Desk desk;
	const auto article = [](const std::string& title) {
		return Json::object({ { "key", kArticleKey }, { "title", title }, { "body_md", "本文" }, { "source_url", "https://example.test/a" } });
	};
	const celeritas::Answer first = desk.ask(OperationNumber::ai_article_import, article("記事"));
	const celeritas::Answer second = desk.ask(OperationNumber::ai_article_import, article("別の題"));
	CHECK(first.body->at("created").as_bool() && !second.body->at("created").as_bool());
	CHECK_EQ(first.body->at("id").as_number(), second.body->at("id").as_number());
	CHECK_STR(desk.text("SELECT COUNT(*) || title FROM ai_articles"), "1記事");
}

TEST(service_writings_refused, "ほかのサービスからの頼み: 権限の無い相手、利用者の証明、形の違う頼みは断り、何も書かない") {
	Desk desk;
	CHECK(is_refused(desk.reader.call(desk.cernere, OperationNumber::diary_section_put, section("x")), ErrorCode::forbidden));
	CHECK(is_refused(desk.reader.call(desk.cernere, OperationNumber::diary_section_read, Json::object({ { "date", "2026-12-26" }, { "source", "a" } })), ErrorCode::not_found));
	CHECK(is_refused(desk.concordia.call(desk.cernere, OperationNumber::diary_section_put, section("x"), "subject"), ErrorCode::unauthenticated));
	Json odd = section("x");
	odd.set("more", "y");
	Json numbered = section("x");
	numbered.set("title", 5);
	Json dated = section("x");
	dated.set("date", "12/26");
	for (const Json& params : { odd, numbered, dated, section(" "), section(std::string(200 * 1024 + 1, 'x')) }) CHECK(is_refused(desk.ask(OperationNumber::diary_section_put, params), ErrorCode::invalid_argument));
	CHECK(is_refused(desk.ask(OperationNumber::note_import_text, Json::object({ { "external_id", "" }, { "title", "a" }, { "markdown", "b" }, { "source", "c" } })), ErrorCode::invalid_argument));
	CHECK(is_refused(desk.ask(OperationNumber::ai_article_import, Json::object({ { "key", "x" }, { "title", "a" }, { "body_md", "b" }, { "source_url", "https://example.test/" } })), ErrorCode::invalid_argument));
	CHECK_STR(desk.text("SELECT (SELECT COUNT(*) FROM diary_sections) || (SELECT COUNT(*) FROM ai_articles)"), "00");
	CHECK_EQ(desk.imported.load(), 0);
}

TEST(service_notice, "ほかのサービスからの頼み: 知らせはすぐ受け、同じ request_id なら二度送らずに、今の姿を答える") {
	Desk desk;
	Json notice = Json::object({ { "title", "終わった" }, { "source", "actio" }, { "event", "task.completed" }, { "request_id", "notice-1" } });
	CHECK(desk.ask(OperationNumber::notification_send, notice).body.has_value());
	Json last;
	const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20);
	do last = *desk.ask(OperationNumber::notification_send, notice).body;
	while (last.at("state").as_string() == "pending" && std::chrono::steady_clock::now() < until);
	CHECK_STR(last.at("state").as_string(), "succeeded");
	CHECK_EQ(last.at("sent").as_number() * 10 + last.at("revoked").as_number(), 21.0);
	CHECK_EQ(desk.notified.load(), 1);

	notice.set("title", "別の知らせ");
	CHECK(is_refused(desk.ask(OperationNumber::notification_send, notice), ErrorCode::invalid_argument));
	notice.set("request_id", "notice-2");
	CHECK(is_refused(desk.reader.call(desk.cernere, OperationNumber::notification_send, notice), ErrorCode::forbidden));
	notice.set("url", "javascript:alert(1)");
	CHECK(is_refused(desk.ask(OperationNumber::notification_send, notice), ErrorCode::invalid_argument));
	notice.set("url", "/");
	notice.set("task_id", 5);
	CHECK(is_refused(desk.ask(OperationNumber::notification_send, notice), ErrorCode::invalid_argument));
	CHECK_EQ(desk.notified.load(), 1);
}
