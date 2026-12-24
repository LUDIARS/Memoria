// Domain: discord-integration
//Discord の Bot の小さな決まり。投稿と登録の全体は native/parity/cases/discord*.mjs で Node 版と比べる。期待する値は Node 版で出したもの
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "discord/activity_capture.hpp"
#include "discord/book_commands.hpp"
#include "discord/event_desk.hpp"
#include "discord/message_router.hpp"
#include "discord/settings.hpp"
#include "discord/task_card.hpp"
#include "discord/task_links.hpp"
#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

TEST(discord_web_address, "Discord: 発言の中の最初の番地") {
	const std::pair<const char*, const char*> samples[] = {
		{ "", "" }, { "http", "" }, { "http://", "" }, { "https:// a", "" }, { "HTTP://a", "" }, { "見て https://a.test/x?y=1#z 。", "https://a.test/x?y=1#z" }, { "<http://a>", "http://a" }, { "(https://a.test/)", "https://a.test/" },
		{ "http://<https://b", "https://b" }, { "xhttp://a\"b", "http://a" }, { "https://a.test/日本　語", "https://a.test/日本" }, { "httphttps://a", "https://a" }, { "https://a'b", "https://a" },
	};
	for (const auto& [text, address] : samples) CHECK_STR(discord::first_web_address(text), address);
}

TEST(discord_clock, "Discord: 時刻の設定") {
	CHECK(discord::read_clock(" 6:05 ") == (discord::Clock{ 6, 5 }));
	CHECK(discord::read_clock("23:59") == (discord::Clock{ 23, 59 }));
	for (const char* wrong : { "", "24:00", "1:60", "1:5", "001:00", "a:00", "1:0a", "10", ":30", "1:000" }) CHECK(!discord::read_clock(wrong));
}

TEST(discord_rating_button, "Discord: 本の★のボタン") {
	const auto rating = discord::read_rating_button("book-rate:12:5");
	CHECK(rating && rating->book_id == 12 && rating->stars == 5);
	for (const char* wrong : { "", "book-rate:", "book-rate:1", "book-rate:1:0", "book-rate:1:6", "book-rate:0:1", "book-rate:-1:1", "book-rate:1.5:1", "book-rate:x:1", "book-rate:1:1:1", "book-rate::3", "memoria_task_done:1" }) CHECK(!discord::read_rating_button(wrong));
}

TEST(discord_task_card, "Discord: 登録したタスクの文") {
	const std::int64_t now = js::parse_date("2026-06-09T12:00:00").value();
	const auto due_line = [&](const char* due) { return discord::task_card({ .title = "x", .due_at = due }, now); };
	CHECK_STR(due_line("2026-06-09T23:59"), "📝 **タスク登録**: x\n🟡 今日 06/09 23:59");
	CHECK_STR(due_line("2026-06-09T00:00"), "📝 **タスク登録**: x\n🟡 今日 06/09 00:00");
	CHECK_STR(due_line("2026-06-08T23:59"), "📝 **タスク登録**: x\n🔴 期限超過 06/08 23:59");
	CHECK_STR(due_line("2026-06-10T00:00"), "📝 **タスク登録**: x\n期限 06/10 00:00");
	CHECK_STR(due_line("いつか"), "📝 **タスク登録**: x");
	CHECK_STR(discord::task_card({ .title = "x", .details = " \n ", .category = " , memo" }, now), "📝 **タスク登録**: x");
}

TEST(discord_task_links, "Discord: 発言とタスクの対。壊れた設定は無いものとし、古いものから捨てる") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	constexpr const char* kKey = "features.discord.task_links";
	const auto link = [](double id, const std::string& source, const std::string& reply) { return discord::TaskLink{ id, "c", source, reply, "t" }; };
	for (const char* broken : { "", "{", "5", "{}", R"([null,5,"x",{},{"taskId":"x"},{"taskId":0,"sourceChannelId":"c","sourceMessageId":"m"},{"taskId":1,"sourceMessageId":"m"}])" }) {
		settings::save(db, { { kKey, broken } });
		CHECK(!discord::link_of_source(db, "m"));
	}
	settings::save(db, { { kKey, R"([{"taskId":"7","sourceChannelId":1,"sourceMessageId":2,"replyMessageId":0}])" } });
	CHECK_EQ(discord::link_of_source(db, "2")->task_id, 7);
	CHECK(!discord::link_of_reply(db, ""));

	discord::remember_link(db, link(1, "a", "ra"));
	discord::remember_link(db, link(1, "b", "rb"));		//同じタスク
	discord::remember_link(db, link(2, "b", ""));		//同じ発言
	CHECK(!discord::link_of_source(db, "a"));
	CHECK(!discord::link_of_reply(db, "rb"));
	CHECK_EQ(discord::link_of_source(db, "b")->task_id, 2);
	discord::forget_link(db, 7);
	CHECK_STR(settings::load(db).text(kKey), R"([{"taskId":2,"sourceChannelId":"c","sourceMessageId":"b","replyMessageId":null,"createdAt":"t"}])");

	Json many = Json::array();
	for (int i = 1; i <= 1000; ++i) many.push_back(Json::object({ { "taskId", i }, { "sourceChannelId", "c" }, { "sourceMessageId", "m" + std::to_string(i) }, { "createdAt", "t" } }));
	settings::save(db, { { kKey, many.dump() } });
	discord::remember_link(db, link(5000, "new", "r"));
	CHECK(!discord::link_of_source(db, "m1"));
	CHECK(discord::link_of_source(db, "m2").has_value());
	CHECK_EQ(discord::link_of_reply(db, "r")->task_id, 5000);
}

TEST(discord_event_order, "Discord: 全部のサーバーが届くまで発言を取っておき、使えるようになるのは 1 度だけ") {
	db::SharedDatabase database(testing_support::memory_db());
	database.with(db::ensure_all_schemas);
	discord::ChannelBook channels;
	std::vector<std::string> seen;
	discord::EventDesk desk(channels, discord::ActivityCapture(database, channels, [](db::Database&, const discord::Activity&) {}, {}), {
		.on_ready = [&](const std::string& application) { seen.push_back("ready " + application); },
		.on_message = [&](const Json& data) { seen.push_back(data.at("id").as_string()); },
		.on_reaction = [](const Json&) {}, .on_interaction = [](const Json&) {},
	}, {});
	const auto message = [&](const char* id) { desk.receive({ "MESSAGE_CREATE", Json::object({ { "id", id } }) }, 0); };
	const Json ready = Json::parse(R"({"application":{"id":"9"},"guilds":[{"id":"1"},{"id":"2"}]})");
	desk.receive({ "READY", ready }, 0);
	message("early");
	desk.receive({ "GUILD_CREATE", Json::parse(R"({"id":"1","channels":[{"id":"5","name":"task","type":0,"parent_id":"4"}]})") }, 0);
	CHECK_EQ(seen.size(), 0U);
	desk.receive({ "GUILD_DELETE", Json::parse(R"({"id":"2","unavailable":true})") }, 0);
	message("later");
	desk.receive({ "READY", ready }, 0);
	desk.stop_waiting(0);
	message("again");
	CHECK(seen == (std::vector<std::string>{ "ready 9", "early", "later", "again" }));
	CHECK_STR(channels.find("5")->guild_id, "1");
	CHECK(channels.knows_guild("1") && !channels.knows_guild("2"));
	desk.receive({ "GUILD_DELETE", Json::parse(R"({"id":"1"})") }, 0);
	CHECK(!channels.find("5"));
}
