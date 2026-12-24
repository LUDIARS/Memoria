// Domain: plugin-framework
#include "hooks/install.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <system_error>

#include <lapilli/fs.hpp>
#include <lapilli/process.hpp>
#include <memoria/shared/env.hpp>
#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <memoria/shared/program_path.hpp>
#include <portus/text.hpp>

namespace memoria::mcp::hooks {

namespace fs = std::filesystem;

namespace {

constexpr const char* kFileName = "post-commit";
constexpr std::size_t kMaxHookBytes = 1024 * 1024;

struct Options {
	std::optional<std::string> repo;		//無ければ、この端末の全部のリポ
	bool is_forced = false;
	bool is_print_only = false;
};

Options read_options(const std::vector<std::string>& args) {
	Options options;
	for (std::size_t i = 0; i < args.size(); ++i) {
		if (args[i] == "--force") options.is_forced = true;
		else if (args[i] == "--print") options.is_print_only = true;
		else if (args[i] == "--repo" && i + 1 < args.size()) options.repo = args[++i];
		else if (args[i] != "--global") throw std::invalid_argument("usage: memoria-mcp install-git-hook [--global | --repo <path> | --print] [--force]");
	}
	return options;
}

lapilli::process::Result git_config(std::vector<std::string> args) {
	lapilli::process::Spec spec;
	spec.argv = { "git", "config", "--global" };
	spec.argv.insert(spec.argv.end(), args.begin(), args.end());
	spec.timeout = std::chrono::seconds(10);
	return lapilli::process::run(spec);
}

fs::path home_directory() {
#ifdef _WIN32
	const std::optional<std::string> home = shared::read_env("USERPROFILE");
#else
	const std::optional<std::string> home = shared::read_env("HOME");
#endif
	if (!home || home->empty()) throw std::runtime_error("cannot find the home directory");
	return shared::path_from_utf8(*home);
}

void write_hook(const fs::path& directory, const std::string& script, bool is_forced) {
	const fs::path file = directory / kFileName;
	const std::string shown = shared::utf8_from_path(file);
	if (fs::exists(file) && !is_forced) {
		if (shared::read_file(file, kMaxHookBytes) == script) {
			std::printf("  post-commit is already up to date: %s\n", shown.c_str());
			return;
		}
		throw std::runtime_error(shown + " already exists. Use --force to overwrite.");
	}
	lapilli::fs::write_file_atomic(file, script);
	fs::permissions(file, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
	std::printf("  -> %s\n", shown.c_str());
}

void set_hooks_path(const fs::path& directory, bool is_forced) {
	const std::string wanted = shared::utf8_from_path(directory);
	const std::string current(portus::ecma_trim(git_config({ "core.hooksPath" }).out));
	if (!current.empty() && current != wanted && !is_forced) {
		throw std::runtime_error("git config --global core.hooksPath is already set to: " + current + "\n  Use --force to override, or add the hook to that directory by hand (--print).");
	}
	if (const lapilli::process::Result result = git_config({ "core.hooksPath", wanted }); !result.ok()) throw std::runtime_error("git config failed: " + result.err);
	std::printf("  -> git config --global core.hooksPath %s\n", wanted.c_str());
}

}

std::string post_commit_script(std::string program) {
	std::ranges::replace(program, '\\', '/');
	std::string quoted;
	for (const char c : program) quoted += c == '\'' ? std::string("'\\''") : std::string(1, c);
	return "#!/bin/sh\n# Memoria: commit を活動の記録に残す (memoria-mcp install-git-hook が作った)\nexec '" + quoted + "' hook post-commit\n";
}

int install_git_hook(const std::vector<std::string>& args) {
	const Options options = read_options(args);
	const std::string script = post_commit_script(shared::utf8_from_path(shared::program_path()));
	if (options.is_print_only) {
		std::printf("# %s (chmod +x)\n%s", kFileName, script.c_str());
		return 0;
	}
	if (options.repo) {
		const fs::path hooks = fs::absolute(shared::path_from_utf8(*options.repo)) / ".git" / "hooks";
		if (!fs::is_directory(hooks)) throw std::runtime_error("Not a git repo (no " + shared::utf8_from_path(hooks) + ")");
		write_hook(hooks, script, options.is_forced);
		return 0;
	}
	const fs::path hooks = home_directory() / ".memoria-hooks";
	write_hook(hooks, script, options.is_forced);
	set_hooks_path(hooks, options.is_forced);
	return 0;
}

}
