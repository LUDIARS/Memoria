// Domain: plugin-framework
#include "server_layout.hpp"

#include <system_error>

#include <memoria/shared/path_text.hpp>

namespace memoria::desktop {

namespace fs = std::filesystem;

namespace {

#ifdef _WIN32
constexpr const char* kServerProgram = "memoria-server.exe";
#else
constexpr const char* kServerProgram = "memoria-server";
#endif

bool is_file(const fs::path& path) {
	std::error_code ignored;
	return fs::is_regular_file(path, ignored);
}

bool is_folder(const fs::path& path) {
	std::error_code ignored;
	return fs::is_directory(path, ignored);
}

std::optional<fs::path> path_in(const EnvLookup& env, const char* name) {
	const std::optional<std::string> text = env(name);
	if (!text || text->empty()) return std::nullopt;
	return shared::path_from_utf8(*text);
}

std::optional<fs::path> find_program(const EnvLookup& env, const fs::path& here) {
	if (std::optional<fs::path> chosen = path_in(env, "MEMORIA_SERVER_BIN")) return chosen;
	const fs::path candidates[] = {
		here / kServerProgram,
		here.parent_path() / "server" / kServerProgram,									//<build>/desktop と <build>/server
		here.parent_path().parent_path() / "server" / here.filename() / kServerProgram,	//構成ごとに分かれるビルド (<build>/desktop/Release)
	};
	for (const fs::path& candidate : candidates) {
		if (is_file(candidate)) return candidate;
	}
	return std::nullopt;
}

std::optional<fs::path> find_working_dir(const EnvLookup& env, const fs::path& here) {
	if (std::optional<fs::path> chosen = path_in(env, "MEMORIA_SERVER_DIR")) return chosen;
	if (is_folder(here / "server")) return here / "server";
	for (fs::path folder = here; folder.has_relative_path(); folder = folder.parent_path()) {
		//ほかのリポの server/ を拾わないよう、このリポの印があるときだけ
		if (is_file(folder / "native" / "desktop" / "CMakeLists.txt") && is_folder(folder / "server")) return folder / "server";
	}
	return std::nullopt;
}

}

ServerSearch find_server(const EnvLookup& env, const fs::path& desktop_program) {
	const fs::path here = desktop_program.parent_path();
	const std::optional<fs::path> program = find_program(env, here);
	if (!program || !is_file(*program)) return { std::nullopt, "memoria-server が見つかりません (MEMORIA_SERVER_BIN で場所を指定できます)" };
	const std::optional<fs::path> working_dir = find_working_dir(env, here);
	if (!working_dir || !is_folder(*working_dir)) return { std::nullopt, "memoria-server の作業フォルダが見つかりません (MEMORIA_SERVER_DIR で場所を指定できます)" };
	return { ServerLayout{ *program, *working_dir }, {} };
}

std::vector<std::pair<std::string, std::string>> server_environment(const EnvLookup& env, int port, const std::vector<fs::path>& git_bash_candidates) {
	std::vector<std::pair<std::string, std::string>> added{ { "MEMORIA_PORT", std::to_string(port) } };
	constexpr const char* kGitBash = "CLAUDE_CODE_GIT_BASH_PATH";
	if (!env(kGitBash).value_or("").empty()) return added;
	for (const fs::path& candidate : git_bash_candidates) {
		if (!is_file(candidate)) continue;
		added.emplace_back(kGitBash, shared::utf8_from_path(candidate));
		break;
	}
	return added;
}

std::vector<fs::path> usual_git_bash_places(const EnvLookup& env) {
	std::vector<fs::path> places{ R"(C:\Program Files\Git\bin\bash.exe)", R"(C:\Program Files (x86)\Git\bin\bash.exe)" };
	if (const std::optional<fs::path> home = path_in(env, "USERPROFILE")) {
		places.push_back(*home / "AppData" / "Local" / "Programs" / "Git" / "bin" / "bash.exe");
	}
	return places;
}

}
