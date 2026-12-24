// Domain: llm-observatory
#include "llm_usage/log_files.hpp"

#include <algorithm>
#include <chrono>
#include <system_error>

#include <memoria/shared/path_text.hpp>
#include <portus/util.hpp>

#include "js/plain_order.hpp"

namespace memoria::server::llm_usage {

namespace fs = std::filesystem;

namespace {

//Node の stat().mtimeMs と同じ計算。DB に覚えた値と、ちょうど同じかを比べるので、足す順も揃える
double node_mtime_ms(fs::file_time_type modified) {
	constexpr double kMsPerSecond = 1000;
	constexpr double kNsPerMs = 1'000'000;
	const auto time = std::chrono::clock_cast<std::chrono::system_clock>(modified).time_since_epoch();
	const auto seconds = std::chrono::floor<std::chrono::seconds>(time);
	const auto rest = std::chrono::duration_cast<std::chrono::nanoseconds>(time - seconds);
	return static_cast<double>(seconds.count()) * kMsPerSecond + static_cast<double>(rest.count()) / kNsPerMs;
}

void visit_folder(const fs::path& folder, const runtime::StopFlag& stop, const std::function<void(const fs::path&)>& visit) {
	if (runtime::is_stopped(stop)) throw runtime::Stopped{};
	std::error_code error;
	std::vector<fs::path> folders;
	for (fs::directory_iterator entry(folder, error), end; !error && entry != end; entry.increment(error)) {
		std::error_code unknown;
		const fs::file_type type = entry->symlink_status(unknown).type();
		if (type == fs::file_type::directory) folders.push_back(entry->path());
		else if (type == fs::file_type::regular) visit(entry->path());
	}
	for (const fs::path& inner : folders) visit_folder(inner, stop, visit);
}

}

std::string home_dir(const EnvLookup& env) {
#ifdef _WIN32
	return env("USERPROFILE").value_or("");
#else
	return env("HOME").value_or("");
#endif
}

std::vector<LogRoot> log_roots(const EnvLookup& env) {
	const std::string home = home_dir(env);
	const std::string written = env("CODEX_HOME").value_or("");
	std::vector<LogRoot> roots;
	const auto add = [&](const std::string& base, const std::vector<const char*>& names, const char* provider) {
		if (base.empty()) return;
		fs::path path = shared::path_from_utf8(base);
		for (const char* name : names) path /= name;
		roots.push_back({ shared::utf8_from_path(path.lexically_normal().make_preferred()), provider });
	};
	add(home, { ".claude", "projects" }, kClaudeCode);
	const bool has_codex_home = !written.empty();
	const auto add_codex = [&](const char* folder) {
		if (has_codex_home) add(written, { folder }, kCodexCli);
		else add(home, { ".codex", folder }, kCodexCli);
	};
	add_codex("sessions");
	add_codex("archived_sessions");		//終わった会話の移し先
	return roots;
}

std::vector<LogFile> recent_logs(const std::vector<LogRoot>& roots, double cutoff_ms, const runtime::StopFlag& stop) {
	std::vector<LogFile> found;
	for (const LogRoot& root : roots) {
		for_each_file(root.path, stop, [&](const fs::path& path) {
			if (portus::to_lower(shared::utf8_from_path(path.extension())) != ".jsonl") return;
			std::optional<LogFile> file = look_at(shared::utf8_from_path(path), root.provider);
			if (file && file->modified_ms >= cutoff_ms) found.push_back(std::move(*file));
		});
	}
	std::ranges::stable_sort(found, [](const LogFile& a, const LogFile& b) {
		return a.modified_ms != b.modified_ms ? a.modified_ms < b.modified_ms : js::compare_plain_text(a.path, b.path) < 0;
	});
	return found;
}

std::optional<LogFile> look_at(const std::string& path, const std::string& provider) {
	std::error_code error;
	const fs::path file = shared::path_from_utf8(path);
	if (!fs::is_regular_file(file, error)) return std::nullopt;
	const fs::file_time_type modified = fs::last_write_time(file, error);
	if (error) return std::nullopt;
	const std::uintmax_t size = fs::file_size(file, error);
	if (error) return std::nullopt;
	return LogFile{ .path = path, .provider = provider, .modified_ms = node_mtime_ms(modified), .size_bytes = static_cast<double>(size) };
}

void for_each_file(const std::string& root, const runtime::StopFlag& stop, const std::function<void(const fs::path&)>& visit) {
	visit_folder(shared::path_from_utf8(root), stop, visit);
}

}
