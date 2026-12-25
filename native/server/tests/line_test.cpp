// Domain: line-integration
//応答と DB の行は native/parity/cases/{line,line-relay}.mjs で Node 版と比べる。ここは、文の切り方と、時間の経つもの
#include <chrono>
#include <stdexcept>
#include <vector>

#include <portus/util.hpp>

#include "line/client.hpp"
#include "line_relay/commands.hpp"
#include "line_relay/links.hpp"
#include "line_relay/pending.hpp"
#include "line_relay/relay.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using line_relay::CommandType;
using line_relay::Redeemed;
using portus::Json;

namespace {

constexpr std::int64_t kNow = 1'767'312'000'000;		//2026-01-02T00:00:00Z
constexpr std::int64_t kMinute = 60'000;

db::Database fresh_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

std::string repeated(const char* text, int count) {
	std::string out;
	for (int i = 0; i < count; ++i) out += text;
	return out;
}

}

//期待値は Node 版の splitLineText の結果
TEST(line_split, "LINE: 長い文は、後ろ半分の改行か、上限で切る") {
	using Parts = std::vector<std::string>;
	CHECK_EQ(line::split_text("aaaaaaaa\nbbbbbbbb", 10), (Parts{ "aaaaaaaa", "bbbbbbbb" }));
	CHECK_EQ(line::split_text("aaaaaaaaaa\nb", 10), (Parts{ "aaaaaaaaaa", "b" }));
	CHECK_EQ(line::split_text("aaaaa\nbbbbbbb", 10), (Parts{ "aaaaa\nbbbb", "bbb" }));
	CHECK_EQ(line::split_text("aaaaaa\n\nbbbbb", 10), (Parts{ "aaaaaa\n", "bbbbb" }));
	CHECK_EQ(line::split_text(repeated("x", 100), 10).size(), std::size_t{ 5 });
	CHECK_EQ(line::split_text("あいうえおかきくけこさ", 10), (Parts{ "あいうえおかきくけこ", "さ" }));
	CHECK_EQ(line::split_text("aaaaaaaaa😀b", 10), (Parts{ "aaaaaaaaa", "😀b" }));		//絵文字は割らない (Node 版は割る)
	CHECK(line::split_text("").empty());
}

TEST(line_commands, "LINE: 発言の読み方") {
	const auto read = [](const char* text) { return line_relay::parse_command(text); };
	CHECK(read(" 　つなぐ　１2３456 ").type == CommandType::link);
	CHECK_STR(read("つなぐ１2３456").argument, "123456");
	CHECK(read("つなぐ 1234567").type == CommandType::unknown);
	CHECK(read("つなぐ 12345").type == CommandType::unknown);
	CHECK(read("きょうのタスク　").type == CommandType::today_tasks);
	CHECK(read("今日のタスク x").type == CommandType::unknown);
	CHECK_STR(read("タスク 牛乳\n\tを\x01 買う ").argument, "牛乳 を 買う");
	CHECK(read("タスク").type == CommandType::task);
	CHECK(read("タスクx").type == CommandType::unknown);
	CHECK_STR(read("日記　散歩").argument, "散歩");
}

TEST(line_link_codes, "LINE: つなぐコードは 10 分だけ、1 度だけ使える") {
	db::Database db = fresh_db();
	const line_relay::LinkCode first = line_relay::issue_link_code(db, kNow);
	CHECK_EQ(first.code.size(), std::size_t{ 6 });
	CHECK_STR(first.expires_at, "2026-01-02T00:10:00.000Z");
	CHECK(line_relay::redeem_link_code(db, "user:a", first.code, kNow + 10 * kMinute) == Redeemed::expired);
	CHECK(!line_relay::is_linked(db, "user:a"));
	CHECK(line_relay::redeem_link_code(db, "user:a", first.code, kNow + 10 * kMinute - 1) == Redeemed::linked);
	CHECK(line_relay::redeem_link_code(db, "user:b", first.code, kNow) == Redeemed::used);
	const line_relay::LinkCode second = line_relay::issue_link_code(db, kNow);
	const line_relay::LinkCode third = line_relay::issue_link_code(db, kNow);
	CHECK(second.code == third.code || line_relay::redeem_link_code(db, "user:b", second.code, kNow) == Redeemed::unknown);
	CHECK_EQ(line_relay::count_linked(db), std::int64_t{ 1 });
}

TEST(line_pending, "LINE: 確認待ちは 30 分だけ、同じトークから 1 度だけ取り出せる") {
	db::Database db = fresh_db();
	const auto add = [&] { return line_relay::add_pending(db, "user:a", line_relay::PendingAction::diary, "散歩", kNow); };
	const std::string id = add();
	CHECK(!line_relay::take_pending(db, "user:b", id, kNow));
	CHECK_STR(line_relay::take_pending(db, "user:a", id, kNow).value().text, "散歩");
	CHECK(!line_relay::take_pending(db, "user:a", id, kNow));
	CHECK(!line_relay::take_pending(db, "user:a", add(), kNow + 30 * kMinute));
	CHECK_EQ(testing_support::scalar_int(db, "SELECT COUNT(*) FROM line_relay_pending"), std::int64_t{ 0 });
}

TEST(line_tasks, "LINE: タスクは「はい」で 1 度だけ足し、今日の分は 10 件まで見せる") {
	db::Database db = fresh_db();
	db.exec("INSERT INTO line_relay_links (talk, linked_at) VALUES ('user:a', 'x')");
	db::SharedDatabase database(std::move(db));
	std::vector<std::string> created;
	const line_relay::ConversationDeps deps{ database, {
		.create_task = [&](const std::string& title, const std::string& key, const line_relay::Moment&) { created.push_back(key); return title + "!"; },
		.list_today_tasks = [](const line_relay::Moment&) { return std::vector<std::string>(12, "長い\n題名" + repeated("あ", 60)); },
		.append_diary = {},
	}, {} };
	const auto say = [&](line_relay::EventType type, const std::string& content) {
		return line_relay::reply_to(deps, { { type, "user:a", "r1", content }, { type, "user:a", "r1", "x" } });
	};
	const Json asked = say(line_relay::EventType::text, "タスク 牛乳");
	CHECK_EQ(asked.at("replies").items().size(), std::size_t{ 1 });		//同じ replyToken は 1 度だけ
	const std::string data = asked.at("replies").items().at(0).at("messages").items().at(0).at("quickReply").at("items").items().at(0).at("action").at("data").as_string();
	const auto text_of = [](const Json& reply) { return reply.at("replies").items().at(0).at("messages").items().at(0).at("text").as_string(); };
	CHECK_STR(text_of(say(line_relay::EventType::postback, data)), "「牛乳!」をタスクに足しました。");
	CHECK_STR(text_of(say(line_relay::EventType::postback, data)), "このボタンはもう使えません。もう一度送ってください。");
	CHECK_EQ(created, (std::vector<std::string>{ data.substr(data.rfind(':') + 1) }));
	const std::string listed = text_of(say(line_relay::EventType::text, "きょうのタスク"));
	CHECK(listed.starts_with("今日の未完了タスク (12 件)\n・長い 題名" + repeated("あ", 55) + "\n・"));
	CHECK(listed.ends_with("\n…ほか 2 件"));
}

TEST(line_task_unknown_outcome, "LINE: タスクが足せたか分からないときは、同じ番号のままもう一度「はい」を押せる") {
	db::Database db = fresh_db();
	db.exec("INSERT INTO line_relay_links (talk, linked_at) VALUES ('user:a', 'x')");
	db::SharedDatabase database(std::move(db));
	const std::string id = database.with([](db::Database& own) { return line_relay::add_pending(own, "user:a", line_relay::PendingAction::task, "牛乳", portus::now_ms()); });
	std::vector<std::string> keys;
	const line_relay::ConversationDeps deps{ database, {
		.create_task = [&](const std::string& title, const std::string& key, const line_relay::Moment&) {
			keys.push_back(key);
			if (keys.size() == 1) throw std::runtime_error("timeout");		//Actio は受け取ったが、答えが間に合わなかった
			return title;
		},
		.list_today_tasks = [](const line_relay::Moment&) -> std::vector<std::string> { throw std::runtime_error("no answer"); },
		.append_diary = {},
	}, {} };
	const auto press = [&] { return line_relay::reply_to(deps, { { line_relay::EventType::postback, "user:a", "r1", "mm:yes:" + id } }).at("replies").items().at(0).at("messages").items().at(0); };
	const Json again = press();
	CHECK_STR(again.at("quickReply").at("items").items().at(0).at("action").at("data").as_string(), "mm:yes:" + id);
	CHECK_STR(press().at("text").as_string(), "「牛乳」をタスクに足しました。");
	CHECK_EQ(keys, (std::vector<std::string>{ id, id }));
	CHECK_STR(press().at("text").as_string(), "このボタンはもう使えません。もう一度送ってください。");

	//一つの出来事の失敗で、ほかの出来事への返事を失わない
	const Json replies = line_relay::reply_to(deps, {
		{ line_relay::EventType::text, "user:a", "r1", "きょうのタスク" }, { line_relay::EventType::text, "user:a", "r2", "タスク 卵" },
	}).at("replies");
	CHECK_EQ(replies.items().size(), std::size_t{ 2 });
	CHECK(replies.items().at(0).at("messages").items().at(0).at("text").as_string().starts_with("うまくできませんでした"));
}
