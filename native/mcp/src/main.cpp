// Domain: plugin-framework
//memoria-mcp: Memoria の本体 (HTTP) の外で動く小さな道具。宛先は MEMORIA_URL
//  memoria-mcp                                    MCP サーバ (標準入出力)。Claude Code などが起こす
//  memoria-mcp hook claude-code | codex           UserPromptSubmit のフック
//  memoria-mcp hook post-commit                   git の post-commit のフック
//  memoria-mcp install-git-hook [--global | --repo <path> | --print] [--force]
#include <cstdio>
#include <exception>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include <memoria/shared/env.hpp>
#include <portus/util.hpp>

#include "hooks/activity_post.hpp"
#include "hooks/commit_event.hpp"
#include "hooks/install.hpp"
#include "hooks/prompt_event.hpp"
#include "memoria_client.hpp"
#include "stdio_server.hpp"

namespace {

using namespace memoria::mcp;

int usage() {
	std::fputs("usage: memoria-mcp [hook claude-code | hook codex | hook post-commit | install-git-hook [--global | --repo <path> | --print] [--force]]\n", stderr);
	return 2;
}

std::optional<portus::Json> event_of(const std::string& kind) {
	if (kind == "post-commit") return hooks::commit_event();
	const std::string payload{ std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>() };
	return hooks::prompt_event(kind == "codex" ? hooks::PromptSource::codex : hooks::PromptSource::claude_code, payload, portus::now_ms());
}

//フックの元の仕事を妨げないよう、何があっても黙って 0 で終わる
int run_hook(const std::string& kind) {
	const bool is_talkative = memoria::shared::read_env("MEMORIA_GIT_HOOK_DEBUG") == "1";
	const auto say = [&](const std::string& reason) {
		if (is_talkative && !reason.empty()) std::fprintf(stderr, "[memoria-hook] %s\n", reason.c_str());
	};
	try {
		if (const std::optional<portus::Json> event = event_of(kind)) say(hooks::post_activity(MemoriaClient(memoria_url()).base(), *event));
	} catch (const std::exception& error) {
		say(error.what());
	}
	return 0;
}

int serve() {
	const MemoriaClient memoria(memoria_url());
	std::fprintf(stderr, "[memoria-mcp] connected. backend: %s\n", memoria.base().c_str());
	std::ios::sync_with_stdio(false);
	//既定では、読むたびに cout も書き出す。別のスレッドが書いている途中と重なると、答えの行が混ざる
	std::cin.tie(nullptr);
	serve_stdio(memoria, std::cin, std::cout);
	return 0;
}

}

int main(int argc, char** argv) {
#ifdef _WIN32
	//改行を書き換えさせない
	_setmode(_fileno(stdin), _O_BINARY);
	_setmode(_fileno(stdout), _O_BINARY);
#endif
	const std::vector<std::string> args(argv + 1, argv + argc);
	try {
		if (args.empty()) return serve();
		if (args.size() == 2 && args[0] == "hook" && (args[1] == "claude-code" || args[1] == "codex" || args[1] == "post-commit")) return run_hook(args[1]);
		if (args[0] == "install-git-hook") return hooks::install_git_hook({ args.begin() + 1, args.end() });
	} catch (const std::exception& error) {
		std::fprintf(stderr, "[memoria-mcp] %s\n", error.what());
		return 1;
	}
	return usage();
}
