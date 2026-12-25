// Domain: native-foundation
//見比べの道具の C++ 側。標準入力の JSON にある仕事を順に動かし、結果を JSON で標準出力へ書く。Node 側は native/parity/lib/node-probe.mjs
//  { "openaiBaseUrl", "runs": [{ "settings", "task", "prompt", "tools", "timeoutMs" }], "queue": { "historyLimit", "jobs": [{ "meta", "error" }] },
//    "books": [{ "name" } か { "file" } か { "reply" }], "texts": [html], "photos": [写真のファイル], "shops": [{ "html", "source", "query" }], "forms": [文字], "patterns": [[正規表現, [文]]], "checks": [{ "title", "body", "sources", "terms", "known": [出所の JSON] }], "pages": [html], "rails": [html], "packets": [{ "dir", "names", "connections", "paths" }], "walks": [{ "config", "radius", "steps": [{ "now", "at", "lat", "accuracy" }] }], "background": { "dataDir", "sql", "jobs": [[種類, 引数...]] } }
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <future>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <memoria/shared/env.hpp>
#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/json.hpp>

#include "applications/application_jobs.hpp"
#include "books/llm_bibliography.hpp"
#include "books/names.hpp"
#include "books/reading_records.hpp"
#include "books/suggest_prompt.hpp"
#include "bookmarks/summarize.hpp"
#include "chains/ledger.hpp"
#include "db/json_row.hpp"
#include "db/open.hpp"
#include "domains/domain_jobs.hpp"
#include "jobs/fifo_queue.hpp"
#include "jobs/queues.hpp"
#include "home_presence/settings.hpp"
#include "home_presence/watcher.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/nfkc.hpp"
#include "js/regexp.hpp"
#include "llm/runner.hpp"
#include "outbound_check/note_transfer.hpp"
#include "packet_monitor/routes.hpp"
#include "page_metadata/page_jobs.hpp"
#include "photo_meta/photo_meta.hpp"
#include "rail_status/kanto_page.hpp"
#include "runtime/temp_dir.hpp"
#include "settings/store.hpp"
#include "shopping/page_offers.hpp"
#include "shopping/settings.hpp"
#include "tabula/bookmark_document.hpp"
#include "tabula/saved_page.hpp"

namespace {

using namespace memoria::server;
using portus::Json;

llm::Task find_task(const std::string& name) {
	const auto tasks = llm::all_tasks();
	const auto found = std::find_if(tasks.begin(), tasks.end(), [&](const llm::TaskInfo& task) { return task.name == name; });
	if (found == tasks.end()) throw std::invalid_argument("unknown task: " + name);
	return found->task;
}

settings::Values values_of(const Json& object) {
	std::map<std::string, std::string, std::less<>> values;
	for (const auto& [key, value] : object.members()) values.emplace(key, value.as_string());
	return settings::Values(std::move(values));
}

llm::Request request_of(const Json& run) {
	llm::Request request;
	request.task = find_task(run.at("task").as_string());
	request.prompt = run.at("prompt").as_string();
	if (const Json* tools = run.find("tools")) {
		for (const Json& tool : tools->items()) request.tools.push_back(tool.as_string());
	}
	if (const Json* timeout = run.find("timeoutMs")) request.timeout_ms = static_cast<int>(timeout->as_number());
	return request;
}

Json run_llm(const Json& input) {
	settings::Values values = values_of(Json::object());
	llm::RunnerOptions options;
	options.config = [&values] { return llm::load_config(values, memoria::shared::read_env); };
	options.openai_base_url = input.at("openaiBaseUrl").as_string();
	llm::Runner runner(std::move(options));
	Json results = Json::array();
	for (const Json& run : input.at("runs").items()) {
		values = values_of(run.at("settings"));
		try {
			results.push_back(Json::object({ { "reply", runner.run(request_of(run)) } }));
		} catch (const std::exception& error) {
			results.push_back(Json::object({ { "error", error.what() } }));
		}
	}
	return results;
}

//先頭の仕事を止めたまま 1 回、全部終わってからもう 1 回覗く
Json run_queue(const Json& input) {
	jobs::FifoQueue queue(portus::Logger{}, static_cast<std::size_t>(input.at("historyLimit").as_number()));
	std::promise<void> gate;
	const std::shared_future<void> opened = gate.get_future().share();
	std::vector<std::future<void>> finished;
	for (const Json& job : input.at("jobs").items()) {
		finished.push_back(queue.enqueue(job.at("meta"), [opened, error = job.at("error")] {
			opened.wait();
			if (error.is_string()) throw std::runtime_error(error.as_string());
		}));
	}
	while (!queue.status().is_running) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	Json out = Json::array({ queue.snapshot() });
	gate.set_value();
	for (const auto& one : finished) one.wait();
	out.push_back(queue.snapshot());
	return out;
}

Json page_texts(const Json& htmls) {
	Json out = Json::array();
	for (const Json& html : htmls.items()) out.push_back(bookmarks::page_text(html.as_string()));
	return out;
}

Json photo_metas(const Json& paths) {
	Json out = Json::array();
	for (const Json& path : paths.items()) {
		const std::optional<std::string> file = memoria::shared::read_file(memoria::shared::path_from_utf8(path.as_string()), std::numeric_limits<std::size_t>::max());
		if (!file) throw std::runtime_error("cannot read " + path.as_string());
		const photo_meta::PhotoMeta meta = photo_meta::read_photo_meta(*file);
		out.push_back(Json::object({
			{ "capturedAt", meta.taken_at_ms ? Json(js::iso_string(static_cast<double>(*meta.taken_at_ms))) : Json() },
			{ "lat", meta.lat ? Json(*meta.lat) : Json() }, { "lon", meta.lon ? Json(*meta.lon) : Json() },
		}));
	}
	return out;
}

Json shop_offers(const Json& shops) {
	Json out = Json::array();
	for (const Json& shop : shops.items()) {
		const std::vector<shopping::Source> sources = shopping::enabled_sources(Json::object({ { "sources", Json::array({ shop.at("source") }) } }));
		const shopping::PageOrigin page{ sources.front().page_url, "2026-01-02T03:04:05.678Z" };
		out.push_back(shopping::to_json(shopping::read_offers(shop.at("html").as_string(), sources.front(), page, js::string_only(shop.at("query")))));
	}
	return out;
}

Json compatibility_forms(const Json& texts) {
	Json out = Json::array();
	for (const Json& text : texts.items()) out.push_back(js::nfkc(text.as_string()));
	return out;
}

Json pattern_tests(const Json& patterns) {
	Json out = Json::array();
	for (const Json& written : patterns.items()) {
		try {
			const js::RegExp pattern(written.items().at(0).as_string());
			Json found = Json::array();
			for (const Json& text : written.items().at(1).items()) found.push_back(pattern.test(text.as_string()));
			out.push_back(std::move(found));
		} catch (const std::invalid_argument& error) {
			out.push_back(error.what());
		}
	}
	return out;
}

//外へ出す前の検査。見つけた場所まで比べる
Json note_checks(const Json& inputs) {
	Json out = Json::array();
	std::vector<outbound_check::NoteCheck> all;
	for (const Json& input : inputs.items()) {
		outbound_check::ProjectNames projects;
		for (const Json& sources : input.at("known").items()) projects.collect(sources.as_string());
		std::vector<std::string> terms;
		for (const Json& term : input.at("terms").items()) terms.push_back(term.as_string());
		const outbound_check::NoteCheck checked = outbound_check::check_note({ static_cast<std::int64_t>(all.size()) + 1, input.at("title").as_string(), input.at("body").as_string(), js::string_only(input.at("sources")) }, terms, projects);
		Json findings = Json::array();
		for (const auto& [check, finding] : checked.findings) {
			findings.push_back(Json::array({ outbound_check::name_of(check), finding.field, finding.rule, finding.index }));
		}
		out.push_back(Json::object({ { "disposition", outbound_check::name_of(checked.disposition) }, { "findings", findings } }));
		all.push_back(checked);
	}
	const Json report = outbound_check::transfer_report(all, 3);
	out.push_back(report);
	out.push_back(outbound_check::show_transfer_report(report));
	return out;
}

//保存したページから読んだ会話・Notion のブロック・本文
Json saved_pages(const Json& htmls) {
	Json out = Json::array();
	for (const Json& html : htmls.items()) {
		Json read = Json::array();
		for (const char* const source : { "chatgpt", "claude", "gemini", "other" }) {
			tabula::SavedPage chat = tabula::read_chat_page(html.as_string(), source);
			read.push_back(Json::array({ chat.title, std::move(chat.parts) }));
		}
		tabula::SavedPage notion = tabula::read_notion_page(html.as_string());
		read.push_back(Json::array({ notion.title, std::move(notion.parts) }));
		read.push_back(tabula::bookmark_document(Json::object({ { "url", "u" }, { "title", "t" }, { "memo", "" }, { "summary", nullptr } }), html.as_string()).elements);
		out.push_back(std::move(read));
	}
	return out;
}

Json reading_records(const std::string& file, books::RecordFormat format) {
	Json out = Json::array();
	for (const books::ReadingRecord& record : books::read_records(file, format)) {
		out.push_back(Json::object({ { "title", record.title }, { "authors", books::json_list(record.authors) }, { "isbn13", books::json_or_null(record.isbn13) }, { "asin", books::json_or_null(record.asin) },
			{ "readOn", books::json_or_null(record.read_on) } }));
	}
	return out;
}

//本の名前の読み方・記録のファイル・LLM の返事
Json book_texts(const Json& samples) {
	Json out = Json::array();
	for (const Json& sample : samples.items()) {
		if (const Json* written = sample.find("name")) {
			const std::string& name = written->as_string();
			out.push_back(Json::array({ books::title_key(name), books::json_or_null(books::guess_series(name)), books::json_or_null(books::normalize_date(name)),
				books::json_or_null(books::normalize_isbn13(name)), books::json_list(books::clean_authors({ name })) }));
		} else if (const Json* file = sample.find("file")) {
			using enum books::RecordFormat;
			out.push_back(Json::array({ reading_records(file->as_string(), automatic), reading_records(file->as_string(), csv), reading_records(file->as_string(), clippings) }));
		} else {
			const std::string& reply = sample.at("reply").as_string();
			const std::optional<books::Guess> guess = books::read_guess(reply, "聞いた題名");
			Json proposals = Json::array();
			for (const books::Proposal& one : books::read_proposals(reply)) proposals.push_back(Json::object({ { "title", one.title }, { "author", one.author }, { "reason", one.reason } }));
			out.push_back(Json::array({ guess ? Json::array({ guess->title, books::json_list(guess->authors), books::json_or_null(guess->isbn13) }) : Json(), std::move(proposals) }));
		}
	}
	return out;
}

//運行情報のページ。断ったものは null
Json rail_pages(const Json& htmls) {
	Json out = Json::array();
	for (const Json& html : htmls.items()) {
		try {
			const rail_status::KantoPage page = rail_status::parse_kanto_page(html.as_string());
			Json lines = Json::array();
			for (const rail_status::Line& line : page.lines) lines.push_back(rail_status::to_json(line));
			out.push_back(Json::object({ { "sourceUpdatedAt", page.updated_at }, { "lines", std::move(lines) } }));
		} catch (const std::exception&) {
			out.push_back(nullptr);
		}
	}
	return out;
}

//歩いた跡を 1 点ずつ判定し、出来事と、保存した状態を並べる
Json home_walks(const Json& walks) {
	Json out = Json::array();
	for (const Json& walk : walks.items()) {
		lapilli::sqlite::OpenOptions options;
		options.create = true;
		db::Database database = db::Database::open(":memory:", options);
		db::ensure_all_schemas(database);
		settings::save(database, { { home_presence::kConfigKey, walk.at("config").dump() } });
		db::execute(database, "INSERT INTO work_locations (name, latitude, longitude, is_home, radius_m) VALUES ('家', 35, 139, 1, ?)", { walk.at("radius") });
		Json seen = Json::array();
		for (const Json& step : walk.at("steps").items()) {
			const std::int64_t now = static_cast<std::int64_t>(step.at("now").as_number());
			db::execute(database, "INSERT INTO gps_locations (user_id, recorded_at, lat, lon, accuracy_m) VALUES ('me', ?, ?, 139, ?)",
				{ js::iso_string(step.at("at").as_number()), step.at("lat"), step.at("accuracy") });
			const std::optional<home_presence::Event> event = home_presence::evaluate(database, now);
			seen.push_back(Json::array({ event ? Json(home_presence::name_of(*event)) : Json(), settings::load(database).text(home_presence::kStateKey) }));
		}
		out.push_back(std::move(seen));
	}
	return out;
}

db::Database open_seeded(const Json& input) {
	const std::filesystem::path data_dir = memoria::shared::path_from_utf8(input.at("dataDir").as_string());
	std::filesystem::create_directories(data_dir);
	db::Database database = db::open_database(data_dir);
	db::ensure_all_schemas(database);
	database.exec(input.at("sql").as_string());
	return database;
}

std::vector<std::string> strings_of(const Json& values) {
	std::vector<std::string> out;
	for (const Json& value : values.items()) out.push_back(value.as_string());
	return out;
}

//終わった仕事の見出し。毎回変わる時刻は除く
Json finished_jobs(const jobs::FifoQueue& queue) {
	Json out = Json::array();
	const Json snapshot = queue.snapshot();
	for (const Json& item : snapshot.at("history").items()) {
		Json kept = Json::object();
		for (const auto& [key, value] : item.members()) {
			if (!key.ends_with("At")) kept.set(key, value);
		}
		out.push_back(std::move(kept));
	}
	return out;
}

std::vector<packet_monitor::Connection> connections_of(const Json& items) {
	std::vector<packet_monitor::Connection> out;
	for (const Json& item : items.items()) {
		out.push_back({
			.protocol = item.at("proto").as_string(), .pid = item.at("pid").as_number(), .process = item.at("proc").as_string(), .path = item.at("path").as_string(),
			.local_port = item.at("local_port").as_number(), .remote_address = item.at("remote_ip").as_string(), .remote_port = item.at("remote_port").as_number(),
			.initiated = item.at("initiated").as_string(),
		});
	}
	return out;
}

//通信の記録の口を、決めたプロセスの一覧と名前で動かす
Json packet_reports(const Json& samples) {
	llm::Runner runner{ llm::RunnerOptions{} };
	const runtime::TempDir chain_dir("memoria-parity-probe");
	chains::Ledger chains(chain_dir.path(), portus::Logger{});
	jobs::FifoQueue queue{ portus::Logger{} };
	Json out = Json::array();
	for (const Json& sample : samples.items()) {
		packet_monitor::Monitor monitor({
			.data_dir = memoria::shared::path_from_utf8(sample.at("dir").as_string() + "/data"),
			.env = [&](const char* name) { return std::string_view(name) == "MEMORIA_PACKETMON_LOG_ROOT" ? std::optional(sample.at("dir").as_string()) : std::nullopt; },
			.llm = runner, .analysis_queue = queue, .chains = chains, .stop = nullptr, .log = {},
			.read_connections = [&](double) {
				const Json& connections = sample.at("connections");
				return packet_monitor::ConnectionSnapshot{ connections_of(connections.at("sockets")), connections_of(connections.at("events")), connections.at("sysmon_available").as_bool(), connections.at("sysmon_error").as_string() };
			},
			.reverse_lookup = [&](const std::string& address) { return sample.at("names").at(address).as_string(); },
		});
		const http::Routes routes = monitor.routes();
		Json answers = Json::array();
		for (const Json& path : sample.at("paths").items()) {
			portus::RequestContext ctx;
			ctx.target = "/api/packet-monitor/" + path.as_string();
			ctx.path = ctx.target.substr(0, ctx.target.find('?'));
			const auto route = std::ranges::find(routes, ctx.path, &portus::RouteDef::path);
			const Json reply = Json::parse(route->handler(ctx).body);
			Json kept = Json::object();
			for (const auto& [key, value] : reply.members()) if (key != "generated_at" && key != "log_root") kept.set(key, value);
			answers.push_back(std::move(kept));
		}
		out.push_back(std::move(answers));
	}
	return out;
}

Json run_background(const Json& input) {
	db::SharedDatabase database(open_seeded(input));
	llm::RunnerOptions options;
	options.config = [&database] { return llm::load_config(database.with(settings::load), memoria::shared::read_env); };
	llm::Runner runner(std::move(options));
	const runtime::TempDir chain_dir("memoria-parity-probe");
	chains::Ledger chains(chain_dir.path(), portus::Logger{});		//仕事が終わりを知らせてくるので、列より先に置く
	jobs::Queues queues{ portus::Logger{} };
	for (const Json& job : input.at("jobs").items()) {
		const std::string& kind = job.items().at(0).as_string();
		const std::string& subject = job.items().at(1).as_string();
		if (kind == "page") page_metadata::enqueue_new_page({ database, runner, queues.page, nullptr, {} }, subject);
		else if (kind == "domain") domains::enqueue_new_domain({ database, runner, queues.domain, chains }, subject);
		else applications::enqueue_new_application({ database, runner, queues.application, chains }, { subject, job.items().size() > 2 ? strings_of(job.items().at(2)) : std::vector<std::string>{} });
	}
	const jobs::FifoQueue* working[] = { &queues.page, &queues.domain, &queues.application };
	while (std::ranges::any_of(working, [](const jobs::FifoQueue* queue) { return queue->status().depth > 0; })) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	Json out = Json::array();
	for (const jobs::FifoQueue* queue : working) out.push_back(finished_jobs(*queue));
	return out;
}

}

int main() {
	try {
		const std::string text{ std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>() };
		const Json input = Json::parse(text);
		Json out = Json::object({ { "runs", run_llm(input) } });
		if (const Json* queue = input.find("queue")) out.set("queue", run_queue(*queue));
		if (const Json* texts = input.find("texts")) out.set("texts", page_texts(*texts));
		if (const Json* photos = input.find("photos")) out.set("photos", photo_metas(*photos));
		if (const Json* shops = input.find("shops")) out.set("shops", shop_offers(*shops));
		if (const Json* forms = input.find("forms")) out.set("forms", compatibility_forms(*forms));
		if (const Json* patterns = input.find("patterns")) out.set("patterns", pattern_tests(*patterns));
		if (const Json* checks = input.find("checks")) out.set("checks", note_checks(*checks));
		if (const Json* pages = input.find("pages")) out.set("pages", saved_pages(*pages));
		if (const Json* rails = input.find("rails")) out.set("rails", rail_pages(*rails));
		if (const Json* walks = input.find("walks")) out.set("walks", home_walks(*walks));
		if (const Json* samples = input.find("books")) out.set("books", book_texts(*samples));
		if (const Json* samples = input.find("packets")) out.set("packets", packet_reports(*samples));
		if (const Json* background = input.find("background")) out.set("background", run_background(*background));
		std::cout << out.dump() << std::endl;
		return 0;
	} catch (const std::exception& error) {
		std::fprintf(stderr, "memoria-parity-probe: %s\n", error.what());
		return 1;
	}
}
