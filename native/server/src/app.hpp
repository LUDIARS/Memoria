// Domain: service-runtime
#pragma once
//本体を組み立てる: DB・経路の表・層
#include <atomic>
#include <memory>
#include <string>
#include <string_view>

#include <memoria/shared/env.hpp>
#include <portus/http.hpp>
#include <portus/log.hpp>

#include "activity/samplers.hpp"
#include "ai_hub/routes.hpp"
#include "ai_hub/schedule.hpp"
#include "agents/runs.hpp"
#include "applications/application_jobs.hpp"
#include "blackbox/engine.hpp"
#include "bookmarks/background_saver.hpp"
#include "bookmarks/html_files.hpp"
#include "bookmarks/summary_jobs.hpp"
#include "bookmarks/summary_notices.hpp"
#include "books/jobs.hpp"
#include "books/weekly.hpp"
#include "briefing/schedule.hpp"
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "dev_throughput/collector.hpp"
#include "discord/bot.hpp"
#include "diary/diary_jobs.hpp"
#include "diary/entries.hpp"
#include "diary/schedule.hpp"
#include "domains/domain_jobs.hpp"
#include "dig/dig_jobs.hpp"
#include "error_log/store.hpp"
#include "furusato/gift_app.hpp"
#include "goals/evaluations.hpp"
#include "home_presence/watcher.hpp"
#include "jobs/queues.hpp"
#include "jobs/requests.hpp"
#include "line/client.hpp"
#include "line_relay/actions.hpp"
#include "llm/runner.hpp"
#include "llm_usage/sync.hpp"
#include "locations/inbox.hpp"
#include "locations/live_feed.hpp"
#include "mqtt/service.hpp"
#include "packet_monitor/routes.hpp"
#include "page_metadata/page_jobs.hpp"
#include "place_names/resolver.hpp"
#include "meals/meal_jobs.hpp"
#include "meals/photo_files.hpp"
#include "notifications/routes.hpp"
#include "push/sender.hpp"
#include "rail_status/board.hpp"
#include "recommendations/maker.hpp"
#include "recommendations/runs.hpp"
#include "shopping/collector.hpp"
#include "shopping/daily_refresh.hpp"
#include "release_watch/collector.hpp"
#include "release_watch/daily_round.hpp"
#include "rss/background.hpp"
#include "rss/collector.hpp"
#include "rss/editor.hpp"
#include "steam/collector.hpp"
#include "tabula/client.hpp"
#include "tabula/routes.hpp"
#include "tasks/actio_tasks.hpp"
#include "tasks/journal.hpp"
#include "tasks/reminder.hpp"
#include "transit/background_jobs.hpp"
#include "service_link/link.hpp"
#include "uptime/tracker.hpp"
#include "weather/briefing_maker.hpp"
#include "weather/morning_briefing.hpp"
#include "weather/rain_alert.hpp"
#include "wifi/locator.hpp"

namespace memoria::server {

//Thread-safety: thread-compatible。組み立て・start_periodic_tasks・stop は main のスレッドだけが呼ぶ。経路のハンドラは HTTP サーバのスレッドから同時に動く
class App {
public:
	//DB を開いてスキーマを今の形にする
	//link は、ほかのサービスとの接続を開くときだけ渡す
	App(ServerConfig config, std::string version, portus::Logger log, const std::optional<service_link::LinkConfig>& link = std::nullopt);
	~App();
	App(const App&) = delete;
	App& operator=(const App&) = delete;

	//HTTP サーバへ渡す設定。App より先に HTTP サーバを破棄すること (ハンドラが App を参照する)
	[[nodiscard]] portus::HttpServerOptions http_options();

	//時計で動く仕事を始める。待ち受けを始めてから呼ぶ
	void start_periodic_tasks();

	//終わる合図 ("SIGTERM" など) を受けたことを、稼働の記録に残す
	void record_stop(std::string_view signal) { uptime_.record_stop(signal); }

	//裏の仕事と LLM の返事待ちを打ち切り、動いている仕事が終わるのを待つ。HTTP サーバの close (ハンドラを待つ) より先に呼ぶ
	void stop();

	///ws/locations に繋がっている相手へ、生きていることを知らせる。イベントループから 30 秒ごとに呼ぶ
	void ping_live_clients() { live_feed_.ping(); }

private:
	//古い版の日記の大きな列を、ファイルへ出す
	void move_diary_columns();
	//Discord の知らせのきっかけのうち、位置のものを、帰宅と出発の決まりへ移す
	void move_home_triggers();
	//前に終わったときに途中だった仕事を積み直す
	void resume_jobs();
	[[nodiscard]] std::vector<portus::RouteDef> route_table();
	[[nodiscard]] bookmarks::BulkSaveDeps bulk_save_deps();
	[[nodiscard]] bookmarks::SummaryDeps summary_deps() { return { database_, html_files_, llm_, queues_.summary, ledger_, [this](const std::string& title) { summary_notices_.add(title); } }; }
	[[nodiscard]] applications::ApplicationDeps application_deps() { return { database_, llm_, queues_.application, ledger_ }; }
	[[nodiscard]] steam::CollectorDeps steam_deps();
	[[nodiscard]] activity::SamplerDeps sampler_deps();
	[[nodiscard]] place_names::ResolverDeps place_name_deps();
	[[nodiscard]] wifi::LocatorDeps locator_deps();
	[[nodiscard]] rss::EditorDeps feed_editor_deps();
	[[nodiscard]] page_metadata::PageDeps page_deps() { return { database_, llm_, queues_.page, is_stopping_, log_ }; }
	[[nodiscard]] domains::DomainDeps domain_deps() { return { database_, llm_, queues_.domain, ledger_ }; }
	[[nodiscard]] diary::DiaryDeps diary_deps(jobs::FifoQueue& queue) { return { database_, diary_entries_, llm_, ledger_, queue, shared::read_env, notifier() }; }
	[[nodiscard]] push::Notify notifier() { return [this](const push::Notice& notice) { push_.notify(notice); }; }
	[[nodiscard]] line_relay::Actions line_relay_actions();
	//until_ms (UNIX の時刻) を過ぎたら、Actio を待つのをやめる
	[[nodiscard]] tasks::ActioTasks tasks_until(std::int64_t until_ms);
	[[nodiscard]] tasks::JournalDeps task_journal(const tasks::ActioTasks& tasks);
	[[nodiscard]] weather::WeatherDeps weather_deps() { return { database_, rule_engine_, llm_, shared::read_env, is_stopping_ }; }
	[[nodiscard]] meals::MealDeps meal_deps() { return { database_, meal_photos_, llm_, queues_.meal, ledger_, log_ }; }
	[[nodiscard]] ai_hub::DigestDeps article_digest_deps() { return { database_, llm_, article_writer_, ledger_, shared::read_env, log_ }; }
	[[nodiscard]] ai_hub::AdviceDeps advice_deps();
	[[nodiscard]] ai_hub::RouteDeps ai_hub_deps();
	[[nodiscard]] tabula::NoteRouteDeps note_deps();
	[[nodiscard]] goals::GoalSource goal_source();
	[[nodiscard]] briefing::Materials briefing_materials();
	[[nodiscard]] briefing::DiscordOutlet briefing_to_discord();
	[[nodiscard]] discord::BotDeps bot_deps();
	[[nodiscard]] notifications::Deliver deliver_to_devices();
	[[nodiscard]] home_presence::NoticeDeps home_notice_deps();
	[[nodiscard]] furusato::GiftAppDeps gift_app_deps();
	//本文を読む前に断る応答。層を通らないので、見出しと失敗の記録をここで付ける
	[[nodiscard]] portus::Reply refuse_before_body(const std::string& method, std::string_view path, portus::Reply reply);

	ServerConfig config_;
	std::string version_;
	portus::Logger log_;
	//データの置き場を使う本体が自分だけになるまで進まないので、置き場を触るものより先に置く。仕事が終わりを知らせてくるので、仕事を持つものよりも先
	chains::Ledger ledger_;
	db::SharedDatabase database_;
	uptime::Tracker uptime_;				//起動の記録は、ほかの仕事より先に書く
	error_log::Store error_log_;
	bookmarks::HtmlFiles html_files_;
	const diary::Entries diary_entries_;
	meals::PhotoFiles meal_photos_;
	locations::LiveFeed live_feed_;
	locations::Inbox inbox_;		//位置はどこから届いても、ここへ渡す
	const std::shared_ptr<std::atomic<bool>> is_stopping_ = std::make_shared<std::atomic<bool>>(false);
	llm::Runner llm_;
	push::Sender push_;		//仕事が終わったことを知らせるので、下の待ち行列や定期の仕事より先に置く
	bookmarks::SummaryNotices summary_notices_;
	const line::Api line_api_;
	jobs::Queues queues_;			//仕事が上のものを使うので、最初に破棄されるよう最後のほうに置く
	jobs::Requests requests_;
	recommendations::Runs recommendation_runs_;
	recommendations::Maker recommendation_maker_;		//作っている途中の回が上の Runs を使うので、その後に置く
	bookmarks::BackgroundSaver background_saver_;		//DB・ファイル・待ち行列を使うので、それらより後に置く
	rss::Editor feed_editor_;
	rss::Collector feed_collector_;
	rss::Background feed_rounds_;		//上の 2 つを使うので後に置く
	steam::Collector steam_;
	activity::Samplers samplers_;			//上のものを使うので後に置く
	place_names::Resolver place_names_;
	transit::BackgroundJobs transit_jobs_;
	wifi::Locator wifi_locator_;			//見つけた場所を inbox_ から place_names_ へ渡すので、その後に置く
	mqtt::Service mqtt_;					//届いた位置を inbox_ から上のものへ渡すので、その後に置く
	diary::Schedule diary_schedule_;
	shopping::Collector shopping_;
	shopping::DailyRefresh daily_shopping_;
	release_watch::Collector releases_;
	release_watch::DailyRound daily_releases_;
	dev_throughput::Collector dev_throughput_;
	books::Jobs book_jobs_;
	books::WeeklySchedule weekly_books_;
	const tasks::ActioTasks tasks_;			//タスクを読む所は、すべてここから
	llm_usage::UsageSync usage_sync_;
	tasks::Reminder task_reminder_;
	goals::DailyEvaluation goal_evaluation_;
	const tabula::Client tabula_;
	tabula::TextNotes text_notes_;
	const std::unique_ptr<service_link::ServiceLink> service_link_;		//設定したときだけ。受けた頼みが上のものを使うので、後に置く
	agents::Runs agent_runs_;				//上の接続を使うので後に置く
	const ai_hub::Writer article_writer_;
	ai_hub::Schedule article_schedule_;
	blackbox::Engine rule_engine_;
	weather::RainAlert rain_alert_;			//上の判断を使うので後に置く
	weather::BriefingMaker briefings_;
	weather::MorningBriefing morning_briefing_;
	briefing::Schedule briefing_schedule_;
	rail_status::Board rail_board_;
	home_presence::Watcher home_watcher_;
	discord::Bot bot_;
	packet_monitor::Monitor packet_monitor_;
	furusato::GiftApp gift_app_;
};

}
