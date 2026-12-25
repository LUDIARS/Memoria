// Domain: plugin-framework
//送る中身は native/parity/mcp.mjs で Node 版と比べる。ここは、読めない入力と、フックのファイル
#include "hooks/install.hpp"
#include "hooks/prompt_event.hpp"

#include <string>

#include "test.hpp"

using namespace memoria::mcp::hooks;

TEST(hook_prompt, "依頼のフック: 頭の 240 文字だけを残し、元の長さを書く") {
	const std::string long_text(300, 'x');
	const portus::Json event = prompt_event(PromptSource::claude_code, "{\"prompt\":\"" + long_text + "\",\"session_id\":\"s\"}", 0).value();
	CHECK_EQ(event.at("content").as_string().size(), 240u);
	CHECK_EQ(event.at("metadata").at("prompt_length").as_number(), 300);
	CHECK_STR(event.at("ref_id").as_string(), "s:0");
	CHECK_STR(event.at("occurred_at").as_string(), "1970-01-01T00:00:00.000Z");
}

TEST(hook_prompt_sources, "依頼のフック: Codex は user_prompt と sid も見る。読めない入力では何も送らない") {
	const portus::Json event = prompt_event(PromptSource::codex, R"({"user_prompt":"x","sid":"s"})", 0).value();
	CHECK_STR(event.at("kind").as_string(), "codex_prompt");
	CHECK_STR(event.at("content").as_string(), "x");
	CHECK_STR(event.at("metadata").at("session_id").as_string(), "s");
	CHECK_STR(prompt_event(PromptSource::claude_code, R"({"user_prompt":"x"})", 0)->at("content").as_string(), "");
	CHECK(prompt_event(PromptSource::claude_code, "", 0).has_value());
	CHECK_STR(prompt_event(PromptSource::claude_code, "\xEF\xBB\xBF{\"prompt\":\"x\"}", 0)->at("content").as_string(), "x");
	CHECK(!prompt_event(PromptSource::claude_code, "{", 0));
	CHECK(!prompt_event(PromptSource::claude_code, "null", 0));
}

TEST(hook_script, "git のフック: 実行ファイルの場所に空白や ' があっても、sh がそのまま読める") {
	const std::string script = post_commit_script("C:\\Program Files\\it's\\memoria-mcp.exe");
	CHECK(script.find("exec 'C:/Program Files/it'\\''s/memoria-mcp.exe' hook post-commit\n") != std::string::npos);
	CHECK(script.starts_with("#!/bin/sh\n"));
}
