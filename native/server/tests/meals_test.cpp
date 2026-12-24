// Domain: environment-sensing
//受け取り・解析・応答は native/parity/cases/meals.mjs で Node 版と比べる。ここは、わざと変えた所と、ファイルの扱い
#include "meals/meal_jobs.hpp"

#include <filesystem>
#include <string>
#include <thread>

#include <memoria/shared/path_text.hpp>

#include "memory_db.hpp"
#include "meals/upload.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

//<一時の場所>/meals に写真を置く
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
	jobs::FifoQueue queue{ portus::Logger{} };

	meals::MealDeps deps() { return { database, photos, llm, queue, portus::Logger{} }; }

	std::string text(const std::string& sql) {
		return database.with([&](db::Database& db) { return testing_support::scalar_text(db, sql); });
	}

	void wait() const {
		while (queue.status().depth > 0) std::this_thread::yield();
	}

	~Kitchen() {
		queue.request_stop();
		queue.join();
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

TEST(meal_resume, "食事: 起動時に積み直すのは、写真のある途中のものだけ。写真の無いものの内容は書き換えない") {
	Kitchen kitchen;
	kitchen.database.with([](db::Database& db) {
		db.exec("INSERT INTO meals (id, photo_path, eaten_at, description, ai_status) VALUES (1, '', 'x', '手で入れた', 'pending'), (2, 'gone.jpg', 'x', NULL, 'pending'), (3, 'gone.jpg', 'x', NULL, 'done')");
	});
	meals::enqueue_unanalyzed(kitchen.deps());
	const portus::Json jobs = kitchen.queue.snapshot();
	CHECK_EQ(jobs.at("items").items().size() + jobs.at("history").items().size(), std::size_t{ 1 });
	kitchen.wait();
	CHECK_STR(kitchen.text("SELECT group_concat(id || ':' || ai_status || ':' || COALESCE(description, '-'), ' ') FROM meals"), "1:pending:手で入れた 2:error:- 3:done:-");

	meals::enqueue_photo_analysis(kitchen.deps(), 1);
	kitchen.wait();
	CHECK_STR(kitchen.text("SELECT description || ':' || ai_error FROM meals WHERE id = 1"), "手で入れた:photo file missing");
}

TEST(meal_upload_unwritable, "食事: 写真を書けなければ、行も残さない") {
	Kitchen kitchen;
	std::filesystem::remove(kitchen.dir / "meals");
	portus::RequestContext ctx;
	ctx.headers.add("content-type", "multipart/form-data; boundary=b");
	ctx.body = "--b\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"a.jpg\"\r\n\r\nx\r\n--b--\r\n";
	const portus::Reply reply = meals::add_with_photo(kitchen.deps(), ctx);
	CHECK_EQ(reply.status, 500);
	CHECK(reply.body.starts_with("{\"error\":\"write photo: "));
	CHECK_STR(kitchen.text("SELECT COUNT(*) FROM meals"), "0");
	CHECK_EQ(kitchen.queue.status().depth, std::size_t{ 0 });
}
