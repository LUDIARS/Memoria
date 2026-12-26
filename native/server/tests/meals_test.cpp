// Domain: environment-sensing
//受け取り・解析・応答は native/parity/cases/meals.mjs で Node 版と比べる。ここは、わざと変えた所と、ファイルの扱い
#include "meals/meal_jobs.hpp"

#include <filesystem>
#include <string>
#include <thread>

#include <memoria/shared/path_text.hpp>

#include "canned_server.hpp"
#include "memory_db.hpp"
#include "meals/upload.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

//<一時の場所>/meals に写真を置く
//OpenAI 互換の API の応答。content は JSON の文字列の中身
std::string llm_answer(const std::string& content) {
	const std::string body = R"({"choices":[{"message":{"content":")" + content + R"("}}]})";
	return "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

struct Kitchen {
	testing::TempPath name;
	std::filesystem::path dir = memoria::shared::path_from_utf8(name.str() + ".d");
	meals::PhotoFiles photos{ dir / "meals" };
	db::SharedDatabase database{ [] {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		return db;
	}() };
	llm::Runner llm{ [this] {
		llm::RunnerOptions options;
		options.config = [this] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
		return options;
	}() };
	chains::Ledger chains{ dir / "chains", portus::Logger{} };
	jobs::FifoQueue queue{ portus::Logger{} };

	meals::MealDeps deps() { return { database, photos, llm, queue, chains, portus::Logger{} }; }

	std::string text(const std::string& sql) {
		return database.with([&](db::Database& db) { return testing_support::scalar_text(db, sql); });
	}

	void estimate_with(const testing_support::CannedServer& server) {
		database.with([&](db::Database& db) {
			settings::save(db, { { "llm.meal_calorie.provider", "gamma" }, { "llm.gamma.base_url", "http://127.0.0.1:" + std::to_string(server.port()) + "/v1" } });
		});
	}

	void wait() const {
		while (queue.status().depth > 0) std::this_thread::yield();
	}

	~Kitchen() {
		queue.request_stop();
		queue.join();
		chains.join();
		std::error_code error;
		std::filesystem::remove_all(dir, error);
	}
};

}

TEST(meal_photo_names, "食事の写真: ディレクトリの外を指す名前は、読まず、消さない") {
	Kitchen kitchen;
	const std::string saved = kitchen.photos.save(3, ".jpg", "写真");
	CHECK(saved.starts_with("3-") && saved.ends_with(".jpg") && saved.size() == 14);
	CHECK(kitchen.photos.read(saved) == "写真");
	std::filesystem::copy_file(kitchen.dir / "meals" / saved, kitchen.dir / "outside.jpg");
	for (const std::string name : { "../outside.jpg", "..", ".", "", "/etc/hostname", "a/../../outside.jpg", "..\\outside.jpg", "C:x" }) {
		CHECK(!kitchen.photos.find(name));
		CHECK(!kitchen.photos.read(name));
		kitchen.photos.remove(name);
	}
	CHECK(std::filesystem::exists(kitchen.dir / "outside.jpg"));
	kitchen.photos.remove(saved);
	CHECK(!kitchen.photos.find(saved));
}

TEST(meal_resume, "食事: 起動時に、途中の解析と推定を積み直す。写真の無いものの内容は書き換えない") {
	Kitchen kitchen;
	kitchen.database.with([](db::Database& db) {
		db.exec("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status) VALUES (1, '', 'x', '手で入れた', 'pending'), (2, 'gone.jpg', 'x', NULL, 'pending'), (3, 'gone.jpg', 'x', NULL, 'done')");
		db.exec("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status, user_corrected_calories) VALUES (4, '', 'x', '推定は済み', 'pending', 5)");
	});
	testing_support::CannedServer llm({ llm_answer(R"({\"calories\":null})") });		//分からないと答える
	kitchen.estimate_with(llm);
	meals::enqueue_unanalyzed(kitchen.deps());
	const portus::Json jobs = kitchen.queue.snapshot();
	CHECK_EQ(jobs.at("items").items().size() + jobs.at("history").items().size(), std::size_t{ 2 });
	kitchen.wait();
	CHECK_STR(kitchen.text("SELECT group_concat(id || ':' || ai_status || ':' || COALESCE(description, '-'), ' ') FROM meals"), "1:error:手で入れた 2:error:- 3:done:- 4:done:推定は済み");
	CHECK_STR(kitchen.text("SELECT group_concat(ai_error, ' ') FROM meals"), "calorie estimate unavailable photo file missing");
}

TEST(meal_estimate, "食事: 写真の無い食事は、推定が終わると済みになる。写真のある食事の状態は変えない") {
	Kitchen kitchen;
	kitchen.database.with([](db::Database& db) {
		db.exec("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status) VALUES (1, '', 'x', 'うどん', 'pending'), (2, 'a.jpg', 'x', 'うどん', 'error')");
	});
	testing_support::CannedServer llm({ llm_answer(R"({\"calories\":320})"), llm_answer(R"({\"calories\":320})") });
	kitchen.estimate_with(llm);
	for (const double id : { 1.0, 2.0 }) meals::enqueue(kitchen.deps(), meals::Question::whole_meal(id, "うどん"));
	kitchen.wait();
	CHECK_STR(kitchen.text("SELECT group_concat(ai_status || ':' || CAST(user_corrected_calories AS INTEGER), ' ') FROM meals"), "done:320 error:320");
}

TEST(meal_addition_moved, "食事: 足した品の推定は、待つ間に番号がずれても、頼んだ品に入れる") {
	Kitchen kitchen;
	kitchen.database.with([](db::Database& db) {
		db.exec(R"(INSERT INTO meals (id, photo_path, eaten_at, ai_status, additions_json) VALUES (1, '', 'x', 'done', '[{"name":"茶","calories":null},{"name":"パン","calories":null}]'))");
	});
	testing_support::CannedServer llm({ llm_answer(R"({\"calories\":200})"), llm_answer(R"({\"calories\":9})") });
	kitchen.estimate_with(llm);
	meals::enqueue(kitchen.deps(), meals::Question::addition(1, 2, "パン"));		//頼んだときは 3 番目だった
	meals::enqueue(kitchen.deps(), meals::Question::addition(1, 0, "消した品"));
	kitchen.wait();
	CHECK_STR(kitchen.text("SELECT additions_json FROM meals"), R"([{"name":"茶","calories":null},{"name":"パン","calories":200}])");
}

TEST(meal_upload_unwritable, "食事: 写真を書けなければ、行も残さない") {
	Kitchen kitchen;
	std::filesystem::remove(kitchen.dir / "meals");
	portus::RequestContext ctx;
	ctx.headers.add("content-type", "multipart/form-data; boundary=b");
	ctx.body = "--b\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"a.jpg\"\r\n\r\nx\r\n--b--\r\n";
	const portus::Reply reply = meals::receive_photo(kitchen.deps(), ctx);
	CHECK_EQ(reply.status, 500);
	CHECK(reply.body.starts_with("{\"error\":\"write photo: "));
	CHECK_STR(kitchen.text("SELECT COUNT(*) FROM meals"), "0");
	CHECK_EQ(kitchen.queue.status().depth, std::size_t{ 0 });
}
