// Domain: service-runtime
//memoria-server: Memoria の本体 (server/index.ts) の C++ 版。server/ を作業ディレクトリにして起動する
//  memoria-server                       本体を動かす
//  memoria-server migrate --data <dir>  DB だけを今の形にして終わる
//  memoria-server code-volume --months 2025-09,2026-09 --author <名前> …  GitHub のコミットから月ごとの変更行数を集計して終わる
//  memoria-server check-ai-notes [--db <memoria.db>] [--json]  自動で書いた記事を外へ写してよいかを調べて終わる
#include <cstdio>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <memoria/shared/env.hpp>
#include <memoria/shared/path_text.hpp>
#include <memoria/shared/program_path.hpp>
#include <portus/env.hpp>
#include <portus/event_loop.hpp>
#include <portus/log.hpp>
#include <portus/stop_signal.hpp>

#include "app.hpp"
#include "code_volume/command.hpp"
#include "config.hpp"
#include "db/open.hpp"
#include "health/service_version.hpp"
#include "outbound_check/command.hpp"
#include "service_link/link_config.hpp"

namespace {

using namespace memoria;

constexpr int kDrainTimeoutMs = 5000;
constexpr int kLivePingMs = 30'000;

int usage() {
	std::fputs("usage: memoria-server [migrate --data <dir> | check-ai-notes [--db <memoria.db>] [--json] | code-volume --months <月,…> --author <名前> …]\n", stderr);
	return 2;
}

int migrate(std::string_view data_dir) {
	server::db::Database database = server::db::open_database(shared::path_from_utf8(data_dir));
	server::db::ensure_all_schemas(database);
	std::puts("[migrate] schema is up to date");
	return 0;
}

//Node の listen(port) と同じ: IPv6 と IPv4 の両方で待ち、IPv6 の無い環境では IPv4 だけにする
int listen_everywhere(portus::HttpServer& http, int port, const portus::Logger& log) {
	try {
		return http.listen(port, "::");
	} catch (const std::exception& error) {
		log.warn(std::string("cannot listen on IPv6, using IPv4 only: ") + error.what());
		return http.listen(port, "0.0.0.0");
	}
}

//稼働の記録に残す名前。Node 版が書くものと揃える
const char* node_signal_name(portus::StopReason reason) {
	switch (reason) {
	case portus::StopReason::Interrupt: return "SIGINT";
	case portus::StopReason::Terminate: return "SIGTERM";
	case portus::StopReason::Break: return "SIGBREAK";
	case portus::StopReason::Close:
	case portus::StopReason::Logoff:
	case portus::StopReason::Shutdown: return "SIGHUP";
	case portus::StopReason::Requested: break;
	}
	return "beforeExit";
}

int serve(const portus::Logger& log) {
	const std::filesystem::path working_dir = std::filesystem::current_path();
	server::ServerConfig config = server::load_server_config(shared::read_env, working_dir);
	config.program_dir = shared::program_path().parent_path();
	const std::optional<server::service_link::LinkConfig> link = server::service_link::read_link_config(shared::read_env);
	server::service_link::forget_link_secrets();
	server::App app(config, server::health::resolve_service_version(shared::read_env, working_dir), log, link);

	portus::EventLoop loop;
	portus::HttpServer http(loop, app.http_options());
	portus::StopSignal stop(loop, [&](portus::StopReason reason) {
		log.info(std::string("stopping (") + portus::stop_reason_name(reason) + ")");
		app.record_stop(node_signal_name(reason));
		http.drain(kDrainTimeoutMs, [&] { loop.stop(); });
	});
	const int port = listen_everywhere(http, config.port, log);
	log.info("Memoria server listening on http://localhost:" + std::to_string(port));
	log.info("  data dir: " + shared::utf8_from_path(config.data_dir));
	app.start_periodic_tasks();
	loop.set_timer(kLivePingMs, [&app] { app.ping_live_clients(); }, true);
	loop.run();
	app.stop();
	http.close();
	return 0;
}

}

int main(int argc, char** argv) {
	if (argc == 4 && std::string_view(argv[1]) == "migrate" && std::string_view(argv[2]) == "--data") {
		try {
			return migrate(argv[3]);
		} catch (const std::exception& error) {
			std::fprintf(stderr, "[memoria-server] %s\n", error.what());
			return 1;
		}
	}
	if (argc >= 2 && std::string_view(argv[1]) == "check-ai-notes") {
		try {
			return server::outbound_check::run_command({ argv + 2, argv + argc });
		} catch (const std::exception& error) {
			std::fprintf(stderr, "[memoria-server] %s\n", error.what());
			return 1;
		}
	}
	if (argc >= 2 && std::string_view(argv[1]) == "code-volume") {
		try {
			return server::code_volume::run_command({ argv + 2, argv + argc }, shared::read_env);
		} catch (const std::exception& error) {
			std::fprintf(stderr, "%s\n", error.what());
			return 1;
		}
	}
	if (argc != 1) return usage();

	//tsx --env-file-if-exists=.env.secrets と同じファイル。既に入っている環境変数は上書きしない
	portus::load_env(".env.secrets");
	portus::Logger log = portus::logger_from_env("memoria");
	portus::install_terminate_handler(log);
	int code = 1;
	try {
		code = serve(log);
	} catch (const std::exception& error) {
		log.error(std::string("failed to start: ") + error.what());
	}
	log.flush();
	return code;
}
