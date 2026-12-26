// Domain: ai-hub
#include "agents/delegation.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::agents {

using portus::Json;

namespace {

constexpr std::size_t kMaxProjectUnits = 100;
constexpr std::size_t kMaxTitleUnits = 400;
constexpr std::size_t kMaxBodyUnits = 7000;
constexpr std::string_view kTitleMark = "# ";
constexpr std::string_view kProjectMark = "プロジェクト: ";

//制御文字は受け付けてもらえず、改行は頭の 2 行を崩す
std::string one_line(std::string text) {
	constexpr unsigned char kDelete = 0x7F;
	std::ranges::replace_if(text, [](char c) { return static_cast<unsigned char>(c) < ' ' || static_cast<unsigned char>(c) == kDelete; }, ' ');
	return std::string(portus::ecma_trim(text));
}

bool fits(const std::string& text, std::size_t units) {
	return js::slice_units(text, units) == text;
}

//頭の mark を除いた 1 行を取り出し、text をその次の行からにする
std::string take_line(std::string_view& text, std::string_view mark) {
	const std::size_t end = std::min(text.find('\n'), text.size());
	std::string_view line = text.substr(0, end);
	text.remove_prefix(std::min(end + 1, text.size()));
	if (line.starts_with(mark)) line.remove_prefix(mark.size());
	return std::string(line);
}

}

Json to_json(const Submission& submission) {
	return Json::object({
		{ "requestKey", submission.request_key }, { "project", submission.project }, { "title", submission.title }, { "body", submission.body }, { "reference", submission.reference },
	});
}

std::string delegation_body(const Json& task, const Json& project) {
	const std::string title = one_line(task.at("title").as_string());
	const std::string name = one_line(project.at("name").as_string());
	if (title.empty()) throw std::runtime_error("タスクに題が無いので、Concordia に頼めません");
	if (name.empty() || !fits(name, kMaxProjectUnits)) throw std::runtime_error("プロジェクトの名前は、Concordia に登録した名前 (100 字まで) にしてください");
	std::string text = std::string(kTitleMark) + title + "\n" + std::string(kProjectMark) + name + "\nフォルダー: " + one_line(project.at("path").as_string()) + "\n";
	if (js::truthy(task.at("due_at"))) text += "期日: " + js::to_string(task.at("due_at")) + "\n";
	const std::string_view rules = portus::ecma_trim(project.at("rules").as_string());
	if (!rules.empty()) text += "\n## 決まり\n" + std::string(rules) + "\n";
	if (js::truthy(task.at("details"))) text += "\n## 詳細\n" + js::to_string(task.at("details")) + "\n";
	text += "\n## 進め方\n"
		"- 分からない点は、まずコードを読んで判断する\n"
		"- 試験、型の検査、lint があれば動かす\n"
		"- 終わったら、したことを 3〜5 行にまとめる";
	if (!fits(text, kMaxBodyUnits)) throw std::runtime_error("頼む文が長すぎます (Concordia が受けるのは 7000 字まで)。タスクの詳細か、プロジェクトの決まりを短くしてください");
	return text;
}

Submission submission_of(const Json& run) {
	const std::string id = js::to_string(run.at("id"));
	const std::string& body = run.at("prompt").as_string();
	std::string_view rest = body;
	const std::string title = take_line(rest, kTitleMark);
	return {
		//DB を戻して番号が使い回されても、前の委託と取り違えないように、始めた時刻も入れる
		.request_key = "agent-run:" + id + ":" + run.at("started_at").as_string(),
		.project = take_line(rest, kProjectMark),
		.title = js::slice_units(title, kMaxTitleUnits),
		.body = body,
		.reference = "agent-run:" + id,
	};
}

std::optional<Delegation> read_delegation(const Json& json) {
	if (!json.is_object() || !json.at("id").is_string() || !json.at("state").is_string()) return std::nullopt;
	Delegation out{ .id = json.at("id").as_string(), .state = json.at("state").as_string(), .reason = json.at("reason").as_string() };
	if (out.id.empty()) return std::nullopt;
	if (const Json& result = json.at("result"); result.is_object()) {
		out.summary = result.at("summary").as_string();
		out.result_url = result.at("resultUrl").as_string();
	}
	return out;
}

OutlookView outlook_of(std::string_view state) {
	static constexpr std::array<std::pair<std::string_view, OutlookView>, 11> kOutlooks{ {
		{ "awaiting-approval", { "pending", "Concordia で承認を待っています" } },
		{ "queued", { "pending", "承認されました。受け手を待っています" } },
		{ "running", { "running", "受け手が作業しています" } },
		{ "unknown", { "running", "受け手の返事が途絶えました。結果が届くのを待っています" } },
		{ "done", { "done", "", true } },
		{ "failed", { "failed", "作業が失敗しました", true } },
		{ "needs-human", { "failed", "人が決めないと進められないと返ってきました", true } },
		{ "rejected", { "failed", "受け手が断りました", true } },
		{ "expired", { "failed", "承認の期限が過ぎました", true } },
		{ "dismissed", { "cancelled", "Concordia で見送られました", true } },
		{ "withdrawn", { "cancelled", "取り下げました", true } },
	} };
	const auto found = std::ranges::find(kOutlooks, state, &std::pair<std::string_view, OutlookView>::first);
	return found == kOutlooks.end() ? OutlookView{ "running", "Concordia が受け持っています" } : found->second;
}

}
