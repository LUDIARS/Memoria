// Domain: service-runtime
#include "app.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

#include <memoria/shared/env.hpp>
#include <portus/util.hpp>

#include "activity/app_routes.hpp"
#include "activity/event_routes.hpp"
#include "agents/concordia_delegation.hpp"
#include "agents/routes.hpp"
#include "agents/store.hpp"
#include "applications/routes.hpp"
#include "applications/store.hpp"
#include "attendance/routes.hpp"
#include "blackbox/routes.hpp"
#include "bookmarks/fetch_page.hpp"
#include "bookmarks/routes.hpp"
#include "bookmarks/share_routes.hpp"
#include "bookmarks/store.hpp"
#include "bookmarks/summarize.hpp"
#include "bookmarks/transfer_routes.hpp"
#include "books/chat.hpp"
#include "books/routes.hpp"
#include "briefing/routes.hpp"
#include "browsing/routes.hpp"
#include "chains/routes.hpp"
#include "clever_search/routes.hpp"
#include "db/open.hpp"
#include "dev_throughput/routes.hpp"
#include "diary/quick_note.hpp"
#include "diary/routes.hpp"
#include "diary/weekly_jobs.hpp"
#include "dictionary/routes.hpp"
#include "dig/routes.hpp"
#include "dig/store.hpp"
#include "discord/routes.hpp"
#include "domains/routes.hpp"
#include "error_log/routes.hpp"
#include "extension_rules/rules.hpp"
#include "external_chat/routes.hpp"
#include "external_sources/routes.hpp"
#include "furusato/schema.hpp"
#include "health/routes.hpp"
#include "home_presence/legacy_triggers.hpp"
#include "home_presence/routes.hpp"
#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "http/route_table.hpp"
#include "http/same_machine.hpp"
#include "implementation_notes/routes.hpp"
#include "jobs/routes.hpp"
#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "line/routes.hpp"
#include "line/settings.hpp"
#include "line_relay/routes.hpp"
#include "llm/llm_config.hpp"
#include "llm/routes.hpp"
#include "llm_usage/routes.hpp"
#include "locations/routes.hpp"
#include "meals/routes.hpp"
#include "notifications/routes.hpp"
#include "page_metadata/sent_page.hpp"
#include "personality/routes.hpp"
#include "push/routes.hpp"
#include "push/vapid_keys.hpp"
#include "rail_status/routes.hpp"
#include "recommendations/availability.hpp"
#include "recommendations/materials.hpp"
#include "recommendations/on_demand.hpp"
#include "recommendations/routes.hpp"
#include "recommendations/store.hpp"
#include "release_watch/routes.hpp"
#include "repo_watch/routes.hpp"
#include "roadmap/routes.hpp"
#include "rss/articles.hpp"
#include "rss/routes.hpp"
#include "settings/privacy.hpp"
#include "service_link/writings.hpp"
#include "settings/routes.hpp"
#include "settings/store.hpp"
#include "shopping/routes.hpp"
#include "spending_log/routes.hpp"
#include "staleness/routes.hpp"
#include "steam/routes.hpp"
#include "tabula/article_document.hpp"
#include "tabula/local_access.hpp"
#include "tasks/routes.hpp"
#include "tasks/select.hpp"
#include "tendentia/routes.hpp"
#include "transit/routes.hpp"
#include "trends/routes.hpp"
#include "ui/api.hpp"
#include "ui/routes.hpp"
#include "unknown_addresses.hpp"
#include "uptime/routes.hpp"
#include "user_apps/routes.hpp"
#include "user_apps/trends.hpp"
#include "waiting_routes.hpp"
#include "weather/place_judgement.hpp"
#include "weather/rain_judgement.hpp"
#include "weather/routes.hpp"
#include "wifi/current.hpp"
#include "word_clouds/cloud_jobs.hpp"
#include "word_clouds/routes.hpp"
#include "word_clouds/store.hpp"
#include "workplaces/routes.hpp"

namespace memoria::server {

namespace {

constexpr std::size_t kWorkerThreads = 16;
constexpr std::size_t kMaxWaitingRequests = 8;		//外や LLM を待つ要求が使える糸。残りは、死活の確認やすぐ答えられる経路のために空けておく
constexpr std::int64_t kMsPerSecond = 1000;
constexpr std::int64_t kMaxShareWaitMs = 4000;		//Volputas が人格の指標を諦める 10 秒より短く
constexpr double kMaxSharedTasks = 5000;		//性格の傾向の計算に使うタスク
constexpr std::size_t kMaxBodyBytes = 1024 * 1024;		//上限を書いていない経路の本文
constexpr std::size_t kMaxOpenBodyBytes = 16 * 1024 * 1024;		//これより大きな本文は、同じ端末からと確かめてから読む

//Chrome の拡張機能が書き込む経路 (extension/background.js・options.js)。ほかに拡張機能が呼ぶものは、それぞれの条件で通る
constexpr http::RouteName kExtensionRoutes[] = {
	{ "PUT", "/api/extension/rules" },
	{ "POST", "/api/implementation-notes" },
	{ "POST", "/api/notes/from-chat" },
	{ "POST", "/api/notes/from-notion" },
	{ "POST", "/plugins/furusato-nozei/api/bookmarks" },
};

db::Database open_current(const ServerConfig& config) {
	db::Database database = db::open_database(config.data_dir);
	db::ensure_all_schemas(database);
	return database;
}

std::string_view path_of(std::string_view target) {
	return target.substr(0, target.find('?'));
}

}

App::App(ServerConfig config, std::string version, portus::Logger log, const std::optional<service_link::LinkConfig>& link)
	: config_(std::move(config)), version_(std::move(version)), log_(std::move(log)), ledger_(config_.data_dir, log_), database_(open_current(config_)), uptime_(database_, config_.data_dir, log_),
	  error_log_(database_),
	  html_files_(config_.data_dir / "html"),
	  diary_entries_(config_.data_dir),
	  meal_photos_(config_.data_dir / "meals"),
	  inbox_(database_, live_feed_, log_),
	  llm_({
		  .config = [this] { return llm::load_config(database_.with(settings::load), shared::read_env); },
		  .stop = is_stopping_,
		  .log = log_,
	  }),
	  push_({ database_, push::load_or_create_vapid_keys(config_.data_dir, shared::read_env, log_), push::push_service(shared::read_env, is_stopping_), is_stopping_, log_ }),
	  summary_notices_(notifier(), log_),
	  line_api_(line::line_api(shared::read_env, is_stopping_)),
	  queues_(log_),
	  recommendation_runs_(database_, [this](recommendations::Runs& runs, std::int64_t id, const runtime::StopFlag& should_stop) { recommendation_maker_.launch(runs, id, should_stop); }),
	  recommendation_maker_({ database_, llm_, [this] { return llm::load_config(database_.with(settings::load), shared::read_env); } }), background_saver_(bulk_save_deps(), notifier(), is_stopping_, log_),
	  feed_editor_(feed_editor_deps()),
	  feed_collector_({
		  .database = database_, .editor = feed_editor_,
		  .chains = ledger_, .notify = notifier(), .fetch_feed = {},
		  .stop = is_stopping_, .log = log_,
	  }),
	  feed_rounds_({ database_, feed_collector_, is_stopping_, log_ }),
	  steam_(steam_deps()), samplers_(sampler_deps()),
	  place_names_(place_name_deps()), transit_jobs_(database_, shared::read_env, is_stopping_, log_), wifi_locator_(locator_deps()),
	  mqtt_(shared::read_env, [this](const locations::Fix& fix) { (void)inbox_.accept(fix); }, log_),
	  diary_schedule_({
		  .database = database_,
		  .enqueue_diary = [this](const std::string& date) { requests_.diary(date, ""); },
		  .enqueue_weekly = [this](const std::string& week_start) { requests_.weekly(week_start); },
		  .log = log_,
	  }),
	  shopping_(database_, ledger_), daily_shopping_(database_, shopping_, log_),
	  releases_(database_, ledger_, { .env = shared::read_env, .llm = llm_, .stop = is_stopping_ }), daily_releases_(database_, releases_, log_),
	  dev_throughput_({ .database = database_, .chains = ledger_, .env = shared::read_env, .stop = is_stopping_, .log = log_, .search_gap = dev_throughput::search_gap(shared::read_env) }),
	  book_jobs_({ database_, llm_, { shared::read_env, is_stopping_, log_ }, ledger_ }), weekly_books_(book_jobs_, log_),
	  tasks_(database_, shared::read_env, is_stopping_),
	  usage_sync_({
		  .database = database_, .env = shared::read_env, .chains = ledger_,
		  .llm_config = [this] { return llm::load_config(database_.with(settings::load), shared::read_env); },
		  .stop = is_stopping_, .log = log_,
	  }),
	  task_reminder_({
		  .database = database_, .tasks = tasks_,
		  .notify = notifier(),
		  .stop = is_stopping_, .log = log_,
	  }),
	  goal_evaluation_(database_, goal_source(), log_),
	  tabula_(shared::read_env, is_stopping_),
	  text_notes_(database_, [this](const tabula::Document& document) { return tabula_.import(document); }),
	  service_link_(link ? std::make_unique<service_link::ServiceLink>(*link, [this](const service_link::HasScope& has_scope) {
		  return service_link::writing_operations({ .database = database_, .notes = text_notes_, .log = log_ }, has_scope);
	  }, log_) : nullptr),
	  agent_runs_({
		  .database = database_, .data_dir = config_.data_dir, .record = activity::record, .env = shared::read_env, .stop = is_stopping_, .log = log_,
		  .delegation = service_link_ ? std::make_unique<agents::ConcordiaDelegation>(*service_link_, link->concordia_url) : nullptr,
	  }),
	  article_writer_(llm_, log_),
	  article_schedule_({
		  .database = database_,
		  .make_digest = [this](const std::string& date) { (void)ai_hub::make_digest(article_digest_deps(), date); },
		  .make_advice = [this](const std::string& date) { (void)ai_hub::make_advice(advice_deps(), date); },
		  .log = log_,
	  }),
	  rule_engine_(database_),
	  rain_alert_(weather_deps(), notifier(), log_),
	  briefings_(weather_deps(), ledger_),
	  morning_briefing_(database_, briefings_, notifier(), log_),
	  briefing_schedule_(briefing_materials(), briefing_to_discord(), ledger_, log_),
	  rail_board_(rail_status::kanto_page_loader(shared::read_env, is_stopping_), log_, portus::now_ms),
	  home_watcher_(home_notice_deps()),
	  bot_(bot_deps()),
	  packet_monitor_({ .data_dir = config_.data_dir, .env = shared::read_env, .llm = llm_, .analysis_queue = queues_.ai_analysis, .chains = ledger_, .stop = is_stopping_, .log = log_ }),
	  gift_app_(gift_app_deps()) {
	inbox_.follow([this](std::int64_t id, const locations::Fix& fix) { place_names_.resolve_in_background({ id, fix.at }); });
	requests_.summary = [deps = summary_deps()](double bookmark_id) { bookmarks::enqueue_summary(deps, bookmark_id); };
	requests_.domain = [deps = domain_deps()](const std::string& url) { domains::enqueue_new_domain(deps, url); };
	requests_.page_metadata = [deps = page_deps()](const std::string& url) {
		page_metadata::enqueue_new_page(deps, url);
	};
	requests_.application = [deps = application_deps()](const std::string& name, const std::vector<std::string>& titles) {
		applications::enqueue_new_application(deps, { name, titles });
	};
	requests_.diary = [deps = diary_deps(queues_.diary)](const std::string& date, const std::string& improve) { diary::enqueue_diary(deps, date, improve); };
	requests_.weekly = [deps = diary_deps(queues_.weekly)](const std::string& week_start) { diary::enqueue_weekly(deps, week_start); };
	move_diary_columns();
	requests_.meal_vision = [deps = meal_deps()](double id) { meals::enqueue_photo_analysis(deps, id); };
	requests_.meal_calorie = [deps = meal_deps()](double id, int addition_index, const std::string& food_name) {
		meals::enqueue_calorie_estimate(deps, id, addition_index, food_name);
	};
	move_home_triggers();
	resume_jobs();
}

App::~App() {
	stop();
}

void App::stop() {
	*is_stopping_ = true;
	ledger_.request_stop();
	if (service_link_) service_link_->stop();
	recommendation_runs_.stop();
	mqtt_.stop();
	diary_schedule_.stop();
	daily_shopping_.stop();
	daily_releases_.stop();
	dev_throughput_.stop();
	weekly_books_.stop();
	article_schedule_.stop();
	goal_evaluation_.stop();
	task_reminder_.stop();
	agent_runs_.stop();
	usage_sync_.stop();
	rain_alert_.stop();
	morning_briefing_.stop();
	briefing_schedule_.stop();
	rail_board_.stop();
	home_watcher_.stop();
	gift_app_.stop();
	bot_.stop();
	samplers_.stop();
	steam_.stop();
	wifi_locator_.stop();
	transit_jobs_.stop();
	place_names_.stop();
	feed_rounds_.stop();
	queues_.stop();
	summary_notices_.stop();
	ledger_.join();
	live_feed_.release();
}

void App::start_periodic_tasks() {
	samplers_.configure();
	place_names_.start();
	transit_jobs_.start();
	wifi_locator_.start();
	mqtt_.start();
	diary_schedule_.start();
	daily_shopping_.start();
	daily_releases_.start();
	dev_throughput_.start();
	weekly_books_.start();
	article_schedule_.start();
	task_reminder_.start();
	goal_evaluation_.start();
	rain_alert_.start();
	morning_briefing_.start();
	briefing_schedule_.start();
	rail_board_.start();
	home_watcher_.start();
	bot_.start();
	feed_rounds_.start();
}

rss::EditorDeps App::feed_editor_deps() {
	return {
		.database = database_, .llm = llm_, .chains = ledger_,
		.fetch_page = [](const std::string& url, std::chrono::milliseconds timeout, const runtime::StopFlag& stop) { return bookmarks::fetch_page(url, stop, {}, timeout).html; },
		.log = log_,
	};
}

ai_hub::AdviceDeps App::advice_deps() {
	return {
		.database = database_, .llm = llm_,
		.sources = {
			.diaries = diary::list_entries,
			.commits = [](db::Database& db) { return recommendations::recent_activity(db, "git_commit"); },
			.latest_recommendation = recommendations::latest_done, .latest_news_digest = rss::latest_digest,
			.unfinished_tasks = [this](int limit) { return tasks_.unfinished(limit); },
		},
		.chains = ledger_, .log = log_,
	};
}

tabula::NoteRouteDeps App::note_deps() {
	return {
		.database = database_, .client = tabula_, .text_notes = text_notes_, .env = shared::read_env,
		.keep_message = [](db::Database& db, const tabula::ChatMessage& message) {
			external_chat::keep_message(db, { message.source, message.conversation_id, message.role, message.text, message.metadata });
		},
		.find_bookmark = bookmarks::find,
		.ensure_bookmark = [](db::Database& db, const std::string& url, const std::string& title) {
			const std::optional<std::int64_t> known = bookmarks::find_by_url(db, url);
			return known ? *known : bookmarks::insert_unopened(db, { .url = url, .title = title, .html_file = {} });
		},
		.read_snapshot = [this](const std::string& name) { return html_files_.read(name); },
	};
}

ai_hub::RouteDeps App::ai_hub_deps() {
	const auto send_article = [this](const portus::Json& article) { return tabula_.import(tabula::article_document(article)); };
	return {
		.digest = article_digest_deps(), .advice = advice_deps(), .send_to_tabula = send_article,
		.guard_tabula = [](http::Routes routes) { return tabula::local_only_with_links(shared::read_env, std::move(routes)); },
	};
}

steam::CollectorDeps App::steam_deps() {
	const auto register_application = [](db::Database& db, double appid, const steam::StoreApp& app) {
		const bool is_game = app.type == "game" || app.type == "demo";
		applications::save_known(db, "steam:" + js::to_string(appid), { app.name, is_game ? "game" : "other", app.short_description, app.header_image });
	};
	return { database_, ledger_, shared::read_env, is_stopping_, register_application, log_ };
}

activity::SamplerDeps App::sampler_deps() {
	return {
		.database = database_,
		.read_foreground = activity::system_foreground_reader(is_stopping_),
		.classify = [this](const std::string& name, const std::vector<std::string>& titles) { requests_.application(name, titles); },
		.sample_steam = [this] { (void)steam_.sample(); },
		.resolve_steam_names = [this] { steam_.resolve_names_in_background(); },
		.log = log_,
	};
}

void App::move_diary_columns() {
	const std::size_t moved = database_.with([this](db::Database& db) { return diary_entries_.move_large_columns_to_files(db); });
	if (moved > 0) log_.info("[diary] migrated " + std::to_string(moved) + " row(s) to sidecar JSON");
}

void App::move_home_triggers() {
	if (const std::size_t moved = database_.with(home_presence::move_gps_triggers); moved > 0) {
		log_.info("[home-presence] migrated " + std::to_string(moved) + " gps trigger(s) from Discord notify");
	}
}

briefing::Materials App::briefing_materials() {
	return {
		.database = database_, .articles_within = rss::list_fetched_within,
		.unfinished_tasks = [this](double limit) { return tasks_.unfinished(limit); },
		.outside = { shared::read_env, is_stopping_ },
	};
}

briefing::DiscordOutlet App::briefing_to_discord() {
	return { .is_ready = [this] { return bot_.is_ready(); }, .post = [this](const std::vector<std::string>& parts) { return bot_.post_briefing(parts); } };
}

discord::BotDeps App::bot_deps() {
	const discord::BookActions books = {
		.add = [this](const discord::WrittenBook& book) {
			const books::AddedFavorite added = books::add_favorite(book_jobs_, { book.title, book.author, book.rating, book.memo }, portus::now_ms());
			return discord::AddedBook{ added.id, added.message, added.needs_rating };
		},
		.rate = [this](double id, int rating) { return books::rate(database_, id, rating, portus::now_ms()); },
		.shelf = [this](const std::string& words) { return books::shelf_text(database_, words); },
		.check_releases = [this] { return books::check_releases_text(book_jobs_); },
		.refresh_suggestions = [this] { return books::refresh_suggestions_text(book_jobs_); },
		.suggestions = [this] { return books::suggestions_text(database_); },
	};
	return {
		.database = database_, .llm = llm_, .chains = ledger_, .env = shared::read_env, .stop = is_stopping_, .log = log_, .own_port = config_.port,
		.record = [](db::Database& db, const discord::Activity& event) {
			activity::record(db, { event.kind, js::iso_string(static_cast<double>(portus::now_ms())), "discord", event.ref_id, event.content, event.metadata });
		},
		.list_tasks = [this](double limit) { return tasks_.list({ .limit = limit }); },
		.count_due_tasks = [this](std::int64_t now_ms) { return tasks::select_active(tasks_, {}, now_ms).size(); },
		.recommendations = {
			.why_unavailable = [this] { return recommendations::why_unavailable(database_, shared::read_env); },
			.make = [this](const runtime::StopFlag& stop) { return recommendations::make_now(recommendation_runs_, database_, stop ? stop : runtime::StopFlag(is_stopping_)); },
			.cancel = [this] { (void)recommendation_runs_.cancel("取り消しました"); },
		},
		.books = books,
		.announce_books = [this](const std::function<bool(const std::string&)>& announce) { books::announce_news(database_, announce, portus::now_ms()); },
		.find_digest = [this] { return feed_editor_.todays_digest(); },
		.find_diary = [this](const std::string& date) { return database_.with([&](db::Database& db) { return diary_entries_.find(db, date); }); },
	};
}

home_presence::NoticeDeps App::home_notice_deps() {
	return {
		.database = database_,
		.select_tasks = [this](const tasks::Filter& filter, std::int64_t now_ms) { return tasks::select_active(tasks_, filter, now_ms); },
		.senders = {
			.line = [this](const std::string& text) {
				const line::PushResult result = line::push_text(line_api_, database_.with(line::load_settings), text);
				if (!result.is_ok) log_.warn("[line] push failed: " + result.reason);
				return result.is_ok;
			},
			.discord = [this](const std::string& channel, const std::string& text) { return bot_.post(channel, text); },
			.is_discord_ready = [this] { return bot_.is_ready(); },
		},
		.log = log_,
	};
}

place_names::ResolverDeps App::place_name_deps() {
	const auto publish = [this](std::int64_t id, const place_names::Resolution& resolution) {
		live_feed_.publish_place(id, { resolution.name, resolution.address, resolution.source });
	};
	return { database_, shared::read_env, is_stopping_, publish, log_ };
}

wifi::LocatorDeps App::locator_deps() {
	const auto report = [this](const wifi::FoundPosition& found) {
		locations::Fix fix;
		fix.user_id = found.user_id;
		fix.device_id = found.device_id;
		fix.recorded_at = js::iso_string(static_cast<double>(portus::now_ms() / kMsPerSecond * kMsPerSecond));
		fix.at = found.position.at;
		fix.accuracy_m = found.position.accuracy_m;
		fix.raw_json = portus::Json::object({ { "via", "wifi-location" }, { "ap_count", found.access_points }, { "provider", "google-geolocation" } }).dump();
		inbox_.accept(fix);
	};
	return { shared::read_env, wifi::os_commands(*is_stopping_), is_stopping_, report, log_ };
}

furusato::GiftAppDeps App::gift_app_deps() {
	return {
		.database = database_, .llm = llm_, .chains = ledger_,
		.announce = [this](const std::string& text) { return bot_.announce(text); },
		.record_donation = [](db::Database& db, double amount_yen) { user_apps::record_trend(db, furusato::kAppId, "furusato_donation_yen", amount_yen); },
		.log = log_,
	};
}

goals::GoalSource App::goal_source() {
	constexpr double kMaxGoals = 200;
	return {
		.goals = [this] { return tasks_.list({ .kind = "goal", .limit = kMaxGoals }); },
		.everything = [this] { return tasks_.list({ .kind = "all", .limit = tasks::kNoLimit }); },
	};
}

void App::resume_jobs() {
	if (const std::size_t count = bookmarks::enqueue_pending_summaries(summary_deps()); count > 0) {
		log_.info("[startup] re-queuing " + std::to_string(count) + " pending summary job(s)");
	}
	if (const std::vector<std::string> dates = diary::enqueue_pending_diaries(diary_deps(queues_.diary)); !dates.empty()) {
		log_.info("[startup] re-queuing " + std::to_string(dates.size()) + " pending diary job(s): " + dates.front() + (dates.size() > 1 ? " …" : ""));
	}
	meals::enqueue_unanalyzed(meal_deps());
	const auto report = [this](const char* what, std::size_t count) {
		if (count > 0) log_.info("[startup] " + std::to_string(count) + " " + what);
	};
	report("weekly report(s) re-queued", diary::enqueue_pending_weeklies(diary_deps(queues_.weekly)).size());
	report("interrupted dig session(s) marked as failed", database_.with(dig::fail_interrupted));
	report("interrupted word cloud(s) marked as failed", database_.with(word_clouds::fail_interrupted));
	report("interrupted agent run(s) marked as failed", database_.with([](db::Database& db) {
		return agents::settle_interrupted_runs(db, js::iso_string(static_cast<double>(portus::now_ms())));
	}));
	report("delegation(s) to Concordia followed again", agent_runs_.resume());
	//切ってある自動の仕事は、積み直しもしない
	const settings::Values settings = database_.with(settings::load);
	if (settings::feature_enabled(settings, "domain_catalog_auto_classify")) report("domain(s) re-queued", domains::enqueue_pending_domains(domain_deps()));
	if (settings::feature_enabled(settings, "page_metadata_auto_fetch")) report("page(s) re-queued", page_metadata::enqueue_pending_pages(page_deps()));
	if (settings::feature_enabled(settings, "activity_app_sampling_enabled")) report("application(s) re-queued", applications::enqueue_pending_applications(application_deps()));
}

line_relay::Actions App::line_relay_actions() {
	return {
		.create_task = [this](const std::string& title, const std::string& request_key, const line_relay::Moment& at) {
			const portus::Json input = portus::Json::object({ { "source_ref", "line:" + request_key }, { "title", title }, { "details", "" }, { "status", "todo" }, { "kind", "task" },
				{ "creator_type", "human" }, { "due_at", nullptr }, { "category", nullptr } });
			const tasks::ActioTasks hurried = tasks_until(at.until_ms);
			tasks::JournalDeps journal = task_journal(hurried);
			return tasks::create_task(journal, input, at.now_ms).at("title").as_string();
		},
		.list_today_tasks = [this](const line_relay::Moment& at) {
			std::vector<std::string> titles;
			for (const portus::Json& task : tasks::select_active(tasks_until(at.until_ms), {}, at.now_ms)) titles.push_back(task.at("title").as_string());
			return titles;
		},
		.append_diary = [this](const std::string& line, std::int64_t now_ms) {
			database_.with([&](db::Database& db) { diary::append_note(db, diary_entries_, line, now_ms); });
		},
	};
}

tasks::ActioTasks App::tasks_until(std::int64_t until_ms) {
	const tasks::WaitUntil deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(until_ms - portus::now_ms());
	return { database_, shared::read_env, is_stopping_, deadline };
}

tasks::JournalDeps App::task_journal(const tasks::ActioTasks& tasks) {
	return {
		.database = database_, .tasks = tasks,
		.note_in_diary = [this](db::Database& db, const std::string& line, std::int64_t now_ms) { diary::append_note(db, diary_entries_, line, now_ms); },
		.record = activity::record,
	};
}

bookmarks::BulkSaveDeps App::bulk_save_deps() {
	bookmarks::SummaryQueue summaries{
		[this](std::int64_t bookmark_id) { requests_.summary(static_cast<double>(bookmark_id)); },
		[this] { return queues_.summary.status().depth; },
	};
	return { database_, html_files_, std::move(summaries), [](const std::string& url, const runtime::StopFlag& stop) { return bookmarks::fetch_page(url, stop); } };
}

std::vector<portus::RouteDef> App::route_table() {
	//並びは Node 版 (server/index.ts) の登録の順
	http::Routes local;		//LLM 使用量の受け口と、それより後ろ。同じ端末からだけ通す
	http::append(local, llm_usage::routes({ database_, usage_sync_, ledger_, shared::read_env, is_stopping_ }));
	http::append(local, health::routes(version_));
	http::append(local, agents::routes({
		.database = database_, .runs = agent_runs_, .data_dir = config_.data_dir, .find_task = [this](double id) { return tasks_.find(id); }, .env = shared::read_env, .chains = ledger_,
	}));
	http::append(local, workplaces::routes(database_, is_stopping_));
	http::append(local, attendance::routes(database_, shared::read_env));
	http::append(local, discord::routes(database_, bot_, shared::read_env, ledger_));
	http::append(local, home_presence::routes(home_notice_deps(), shared::read_env, ledger_));
	http::append(local, line::routes(database_, shared::read_env, line_api_, ledger_));
	http::append(local, line_relay::routes({ database_, line_relay_actions(), log_ }, shared::read_env, ledger_));
	http::append(local, activity::app_routes(database_, samplers_));
	http::append(local, applications::routes(application_deps()));
	http::append(local, steam::routes(database_, steam_, ledger_));
	http::append(local, personality::routes({
		.database = database_,
		.tasks = [this] { return tasks_until(portus::now_ms() + kMaxShareWaitMs).list({ .kind = "all", .limit = kMaxSharedTasks }); },
		.diaries = diary::list_entries,
		.activities = [](db::Database& db, double limit) { return activity::recent(db, std::nullopt, limit); },
	}));
	const spending_log::RouteDeps spending{ database_, shared::read_env, is_stopping_, ledger_ };
	http::append(local, spending_log::insight_routes(spending));
	http::append(local, spending_log::advice_routes(spending));
	http::append(local, spending_log::sync_routes(spending));
	http::append(local, implementation_notes::routes(database_));
	http::append(local, push::routes(database_, push_));
	http::append(local, notifications::routes([this](const portus::Json& payload) { return push_.send_to_all(payload); }));
	http::append(local, gift_app_.routes());
	http::append(local, user_apps::routes(database_, { { furusato::kAppId, "ふるさと納税", "🎁", "控除上限シミュレーション・返礼品管理・AIサジェスト・発送通知", [this] { return gift_app_.is_open(); } } }));
	http::append(local, extension_rules::routes(database_));
	http::append(local, tabula::browser_routes(shared::read_env, is_stopping_));
	http::append(local, tabula::reader_routes(shared::read_env, is_stopping_));
	http::append(local, tabula::note_routes(note_deps()));
	http::append(local, error_log::routes(error_log_));
	http::append(local, settings::routes(database_, config_, shared::read_env, ledger_, [this] { samplers_.configure(); }));
	http::append(local, locations::routes({
		.database = database_, .inbox = inbox_,
		.place_names = {
			.unresolved = [this](double limit) { return place_names_.unresolved_fixes(limit); },
			.resolve = [this](std::span<const place_names::Fix> fixes, double step_ms, const runtime::StopFlag& stop) { return place_names_.resolve_each(fixes, step_ms, stop); },
			.recent_errors = [this] { return place_names_.recent_errors(); },
		},
		.env = shared::read_env, .chains = ledger_,
	}));
	http::append(local, bookmarks::transfer_routes(database_, html_files_));
	http::append(local, bookmarks::share_routes([this](const std::string& url) { background_saver_.save(url); }));
	http::append(local, repo_watch::routes(database_, shared::read_env, is_stopping_, ledger_));
	http::append(local, packet_monitor_.routes());
	http::append(local, llm::routes(database_, config_, shared::read_env));
	http::append(local, jobs::routes(queues_));
	http::append(local, weather::forecast_routes(weather_deps()));
	http::append(local, weather::ensemble_routes(weather_deps(), briefings_, ledger_));
	http::append(local, blackbox::routes(database_, rule_engine_, { weather::kWillRainDomain, weather::kLikelyPlaceDomain }));
	http::append(local, transit::routes(database_, shared::read_env, is_stopping_));
	http::append(local, staleness::routes(database_));
	const rss::RouteDeps feeds{
		database_, feed_collector_, feed_editor_, feed_rounds_, ledger_, is_stopping_, [this](const std::function<portus::Json()>& find_digest) {
			const discord::PostedNews posted = bot_.post_news(find_digest);
			return rss::DiscordPost{ posted.is_ok, posted.reason };
		},
	};
	http::append(local, rss::feed_routes(feeds));
	http::append(local, rss::article_routes(feeds));
	http::append(local, shopping::routes(database_, shopping_, ledger_));
	http::append(local, release_watch::routes(database_, releases_, ledger_));
	http::append(local, books::routes(book_jobs_, ledger_));
	http::append(local, tendentia::routes(shared::read_env, is_stopping_));
	http::append(local, dev_throughput::routes(database_, dev_throughput_, ledger_));
	http::append(local, briefing::routes(briefing_materials(), briefing_to_discord(), ledger_));
	http::append(local, rail_status::routes(rail_board_));
	http::append(local, goals::routes(database_, goal_source(), ledger_));
	http::append(local, roadmap::routes(shared::read_env));
	http::append(local, ai_hub::article_routes(ai_hub_deps()));
	http::append(local, ai_hub::making_routes(ai_hub_deps()));
	http::append(local, health::corpus_manifest_routes(version_));
	http::append(local, unknown_address_routes());

	const bookmarks::BulkSaveDeps saving = bulk_save_deps();
	http::Routes table;		//ここへ先に足すもの (しおり・日記・タスクなど) は、それぞれが自分の条件を持つ
	http::append(table, bookmarks::routes({
		.database = database_, .files = html_files_, .summaries = saving.summaries, .fetch_page = saving.fetch_page, .chains = ledger_,
		.enqueue_summary = [deps = summary_deps()](double id, const chains::WorkPtr& work) { bookmarks::enqueue_summary(deps, id, work); },
		.remember_page = [this](const std::string& url, const std::string& title, const std::string& html) {
			page_metadata::remember_sent_page(database_, url, title, html);
		},
		.latest_word_cloud = word_clouds::latest_of_bookmark,
		.env = shared::read_env,
	}));
	http::append(table, trends::routes(database_, shared::read_env, is_stopping_, ledger_));
	http::append(table, recommendations::routes(database_, recommendation_runs_, shared::read_env));
	http::append(table, browsing::routes({
		.database = database_,
		.open_bookmark = [](db::Database& db, const std::string& url) {
			const std::optional<std::int64_t> id = bookmarks::find_by_url(db, url);
			if (id) bookmarks::record_access(db, *id);
			return id;
		},
		.look_up_domain = [this](const std::string& url) { requests_.domain(url); },
		.look_up_page = [this](const std::string& url) { requests_.page_metadata(url); },
	}));
	http::append(table, bookmarks::bulk_save_routes(saving, ledger_));
	http::append(table, external_sources::routes(database_, shared::read_env));
	http::append(table, activity::event_routes(database_));
	http::append(table, uptime::routes(database_, uptime_));
	http::append(table, dig::routes({ database_, llm_, ledger_, queues_.dig, dig::search_sites(shared::read_env), notifier() }));
	http::append(table, word_clouds::routes({
		.clouds = { database_, llm_, ledger_, queues_.word_cloud },
		.sources = {
			.bookmarks = [](db::Database& db, const std::optional<std::string>& category, int limit) {
				return bookmarks::list(db, { .category = category, .search = {} }, {}, bookmarks::Page{ .limit = static_cast<double>(limit), .offset = 0 });
			},
			.bookmark = bookmarks::find, .dig_session = dig::find,
		},
		.page_text = [this](const portus::Json& bookmark) {
			const std::optional<std::string> html = html_files_.read(bookmark.at("html_path").as_string());
			return html ? bookmarks::page_text(*html) : "";
		},
	}));
	http::append(table, dictionary::routes(database_));
	http::append(table, domains::routes(domain_deps()));
	http::append(table, diary::routes(diary_deps(queues_.diary), diary_deps(queues_.weekly)));
	http::append(table, meals::routes(meal_deps()));
	http::append(table, tasks::routes(task_journal(tasks_)));
	http::append(table, external_chat::routes(database_));
	http::append(table, clever_search::routes(database_, [this] { return tasks_.list({ .kind = "all", .limit = tasks::kNoLimit }); }, ledger_, log_));
	http::append(table, chains::routes(ledger_));
	http::append(table, http::same_machine_or_extension(std::move(local), kExtensionRoutes, shared::read_env));
	table = http::limit_waiting(std::move(table), waiting_routes(), kMaxWaitingRequests);

	//画面は、ここまでの API を同じプロセスの中で呼ぶ。何でも受ける上の最後の行 (404) より先に並べる
	const auto api = std::make_shared<const ui::Api>(table, [this](const std::string& method, std::string_view path, int status, const portus::Logger& log) {
		error_log::record_failure(error_log_, method, path, status, log);
	});
	http::Routes pages = http::same_machine_only(ui::routes(api, ledger_, config_.program_dir, log_));
	http::append(pages, std::move(table));
	table = std::move(pages);
	//本文はハンドラが自分で読む (クエリと混ぜない)
	for (portus::RouteDef& route : table) route.without_body_merge();
	return table;
}

portus::Reply App::refuse_before_body(const std::string& method, std::string_view path, portus::Reply reply) {
	error_log::record_failure(error_log_, method, path, reply.status, log_);
	http::add_security_headers(reply);
	return reply;
}

portus::HttpServerOptions App::http_options() {
	portus::HttpServerOptions options;
	options.routes = route_table();
	ledger_.start();		//操作の宣言は、経路の表を作るときに揃う
	options.middlewares = {
		error_log::capture_failures(error_log_), http::security_headers, http::extension_cors, http::exceptions_to_500,
	};
	options.log = log_;
	options.websocket_upgrade = chains::share_socket(live_feed_.upgrade_options(), ledger_);
	options.worker_threads = kWorkerThreads;
	options.max_body_bytes = kMaxBodyBytes;
	options.max_route_body_bytes = bookmarks::kMaxImportBytes;
	options.body_too_large = [this](const portus::RequestHead& head) {
		return refuse_before_body(head.method, path_of(head.target), http::payload_too_large_reply());
	};
	//どの経路も、知っている所からの要求だけを受ける (http/same_machine.hpp)。
	//大きな本文を受ける経路は、同じ端末からと確かめてから読む。断ると決まっている相手のために溜めない
	options.admit = [this](portus::RequestContext& ctx) -> std::optional<portus::Reply> {
		const http::RequestOrigin request = http::request_origin(ctx);
		const http::MachineNames machine = http::current_machine_names();
		const bool has_large_body = ctx.route->max_body_bytes.value_or(0) > kMaxOpenBodyBytes;
		if (http::is_known_source(request, machine) && (!has_large_body || http::is_same_machine(request, machine))) return std::nullopt;
		return refuse_before_body(ctx.method, ctx.path, http::same_machine_refusal());
	};
	options.routing.strict_paths = true;
	options.routing.head_uses_get = true;
	const auto outside_layers = [](portus::Reply (*make)()) {
		return [make](const portus::RequestHead&) {
			portus::Reply reply = make();
			http::add_security_headers(reply);
			return reply;
		};
	};
	options.not_found = outside_layers(http::not_found_reply);
	options.internal_error = outside_layers(http::internal_error_reply);
	return options;
}

}
