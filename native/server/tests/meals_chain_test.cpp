// Domain: environment-sensing
//食事をチェーンで記録したとき。今の口は native/parity/cases/meals.mjs で Node 版と比べる
#include <filesystem>

#include "chain_bench.hpp"
#include "meals/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kUdon = R"({"calories":320.4,"nutrients":{"protein_g":10.55}})";
constexpr const char* kCurry = R"({"description":"カレー","calories":700,"items":[{"name":"米","calories":300}],"nutrients":{"fat_g":20.5}})";

struct Kitchen : ChainBench {
	explicit Kitchen(std::vector<std::string> replies = {}) : ChainBench(std::move(replies), { "meal_calorie", "meal_vision" }) {
		serve(meals::routes({ database, photos, llm, queue, chains, {} }));
	}

	//写真のフォームをチェーンで送る
	portus::Reply send_photo(const std::string& photo, const char* chain = kChain) const {
		portus::RequestContext ctx;
		ctx.method = "POST";
		ctx.path = "/api/meals";
		ctx.remote_addr = "127.0.0.1";
		ctx.headers.add("host", "127.0.0.1:1");
		ctx.headers.add("content-type", "multipart/form-data; boundary=b");
		const auto part = [](const std::string& name, const std::string& value) { return "--b\r\nContent-Disposition: form-data; name=\"" + name + "\"\r\n\r\n" + value + "\r\n"; };
		ctx.body = part("ctx", std::string(R"({"chain":")") + chain + R"(","call":"1","unitLimit":256})") + part("lat", "35.5") + part("lon", "139.25")
			+ "--b\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"a.jpg\"\r\n\r\n" + photo + "\r\n--b--\r\n";
		return portus::Router(table, { .strict_paths = true }).match("POST", "/api/meals")->def->handler(ctx);
	}

	meals::PhotoFiles photos{ dir.path() / "meals" };
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(meal_manual_chain, "食事のチェーン: 書いた行が先に届き、推定が後から届く。送り直しても行は一つ") {
	Kitchen kitchen({ chat_reply(kUdon) });
	CHECK_STR(refusal(kitchen.begin("/api/meals/manual", R"(,"description":" ")")), "400 MEMORIA_INVALID_ARGUMENT");
	CHECK_STR(refusal(kitchen.begin("/api/meals/manual", R"(,"description":"うどん","lat":"x","lon":"1")")), "400 MEMORIA_INVALID_ARGUMENT");
	const std::string udon = R"(,"description":"うどん","lat":"35.5","lon":"139.25")";
	for (int i = 0; i < 2; ++i) CHECK_EQ(kitchen.begin("/api/meals/manual", udon).status, 200);
	const Json envelope = kitchen.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	const Json saved = unit_named(envelope, "save").at("result").at("meal");
	CHECK_STR(saved.at("ai_status").as_string() + saved.at("lat").as_string(), "pending35.5");
	CHECK_STR(unit_named(envelope, "estimate").at("result").dump(), R"({"calories":320,"nutrients":{"protein_g":"10.6","fat_g":null,"carbs_g":null,"fiber_g":null,"sugar_g":null,"sodium_mg":null}})");
	CHECK_EQ(envelope.at("data").at("meal").at("user_corrected_calories").as_number(), 320.0);
	CHECK_STR(kitchen.text("SELECT COUNT(*) || ai_status || location_source FROM meals"), "1donemanual");
	CHECK_STR(refusal(kitchen.begin("/api/meals/manual", R"(,"description":"そば")")), "409 CHAIN_CONFLICT");
}

TEST(meal_manual_chain_quick, "食事のチェーン: カロリーを付ければ推定せず、推定に失敗しても記録は残る") {
	Kitchen known;
	(void)known.begin("/api/meals/manual", R"(,"description":"うどん","calories":300)");
	CHECK(unit_named(known.finish(), "estimate").is_null());
	CHECK_STR(known.text("SELECT ai_status FROM meals"), "done");

	Kitchen unknown({ chat_reply(R"({"calories":null})") });
	(void)unknown.begin("/api/meals/manual", R"(,"description":"石")");
	const Json failed = unknown.finish();
	CHECK_STR(state_of(failed), "succeeded");
	CHECK_STR(status_of(failed, "estimate"), "failed: not-estimable");
	CHECK_STR(unknown.text("SELECT ai_status || ai_error FROM meals"), "errorcalorie estimate unavailable");
}

TEST(meal_photo_chain, "食事のチェーン: 写真のフォームも、同じチェーンなら一度だけ記録する。写真が違えば断る") {
	Kitchen kitchen({ chat_reply(kCurry) });
	CHECK_STR(refusal(kitchen.send_photo("")), "400 MEMORIA_INVALID_ARGUMENT");
	for (int i = 0; i < 2; ++i) CHECK_EQ(kitchen.send_photo("写真").status, 200);
	const Json envelope = kitchen.finish();
	CHECK_STR(status_of(envelope, "analyze"), "succeeded");
	const Json found = unit_named(envelope, "analyze").at("result");
	CHECK_STR(found.at("description").as_string() + found.at("nutrients").at("fat_g").as_string(), "カレー20.5");
	CHECK_STR(kitchen.text("SELECT COUNT(*) || ai_status || CAST(calories AS INTEGER) || lat FROM meals"), "1done70035.5");
	CHECK_STR(refusal(kitchen.send_photo("別の写真")), "409 CHAIN_CONFLICT");
	CHECK_EQ(std::distance(std::filesystem::directory_iterator(kitchen.dir.path() / "meals"), std::filesystem::directory_iterator()), std::ptrdiff_t{ 1 });
}

TEST(meal_reanalyze_chain, "食事のチェーン: 写真が無くなっていれば、やり直せない失敗にする。同じ食事を調べている仕事には相乗りする") {
	Kitchen gone;
	gone.run("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status) VALUES (1, 'gone.jpg', 'x', '前の結果', 'done')");
	CHECK_STR(refusal(gone.begin("/api/meals/9/reanalyze")), "404 MEMORIA_NOT_FOUND");
	(void)gone.begin("/api/meals/1/reanalyze");
	const Json failed = gone.finish();
	CHECK_STR(state_of(failed), "failed");
	CHECK_STR(status_of(failed, "analyze"), "failed: photo-missing");

	Kitchen busy({ "" });
	busy.run("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status) VALUES (1, '', 'x', 'うどん', 'done')");
	CHECK_EQ(busy.call("POST", "/api/meals/1/reanalyze").status, 200);
	CHECK(busy.asked(1));
	(void)busy.begin("/api/meals/1/reanalyze");
	CHECK_EQ(busy.queue.status().depth, std::size_t{ 1 });
	CHECK(busy.chains.watch(false, "meal-reanalyze", "1").has_value());
	CHECK(!busy.chains.watch(false, "meal-reanalyze", "2").has_value());
}

TEST(meal_chain_cancel, "食事のチェーン: 取り消すと LLM を打ち切る。前の結果があれば済みに戻し、無ければ取り消したことを残す") {
	for (const std::string path : { "/api/meals/1/reanalyze", "/api/meals/manual" }) {
		Kitchen kitchen({ "" });
		const bool is_new = path.ends_with("manual");
		if (!is_new) kitchen.run("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status, calories) VALUES (1, '', 'x', 'うどん', 'done', 300)");
		(void)kitchen.begin(path, is_new ? R"(,"description":"うどん")" : "");
		CHECK(kitchen.asked(1));
		kitchen.cancel();
		CHECK_STR(state_of(kitchen.finish()), "cancelled");
		CHECK(Kitchen::eventually([&] { return kitchen.queue.status().depth == 0; }));
		CHECK(Kitchen::eventually([&] { return kitchen.text("SELECT ai_status || COALESCE(ai_error, '') FROM meals") == (is_new ? "error取り消しました" : "done"); }));
	}
}

TEST(meal_edit_chain, "食事のチェーン: 直しと品の追加も、書いた後に推定する") {
	Kitchen edited({ chat_reply(kUdon) });
	edited.run("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status, calories) VALUES (1, '', 'x', 'そば', 'done', NULL)");
	(void)edited.begin("/api/meals/1", R"(,"user_corrected_description":"うどん","user_corrected_calories":null)");
	CHECK_STR(status_of(edited.finish(), "estimate"), "succeeded");
	CHECK_STR(edited.text("SELECT user_corrected_description || CAST(user_corrected_calories AS INTEGER) FROM meals"), "うどん320");

	Kitchen added({ chat_reply(kUdon) });
	added.run("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status) VALUES (1, '', 'x', 'そば', 'done')");
	CHECK_STR(refusal(added.begin("/api/meals/1/additions", R"(,"name":"")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)added.begin("/api/meals/1/additions", R"(,"name":"うどん","added_at":"2026-12-26T00:00:00.000Z")");
	CHECK_STR(added.finish().at("data").at("meal").at("additions_json").as_string(), R"([{"name":"うどん","calories":320,"added_at":"2026-12-26T00:00:00.000Z"}])");
}
