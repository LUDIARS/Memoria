// Domain: code-volume
#include <algorithm>
#include <string_view>

#include <lapilli/js_math.hpp>

#include "code_volume/report.hpp"

namespace memoria::server::code_volume {

using portus::Json;

namespace {

constexpr const char* kStyle = R"css(:root { --bg:#fbfaf7; --fg:#1d1f23; --muted:#6b7078; --line:#e3e0d8; --accent:#2f6fd0; --warn:#a6501a; --card:#ffffff; }
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) { --bg:#16181c; --fg:#e8e6e1; --muted:#9aa0a8; --line:#2c3036; --accent:#7aa7ff; --warn:#f0a36b; --card:#1d2025; } }
:root[data-theme="dark"] { --bg:#16181c; --fg:#e8e6e1; --muted:#9aa0a8; --line:#2c3036; --accent:#7aa7ff; --warn:#f0a36b; --card:#1d2025; }
* { box-sizing: border-box; }
body { margin:0; background:var(--bg); color:var(--fg); font:15px/1.6 system-ui, "Hiragino Sans", "Yu Gothic UI", sans-serif; }
main { max-width:1040px; margin:0 auto; padding:24px 16px 48px; }
h1 { font-size:22px; margin:0 0 4px; }
.muted { color:var(--muted); }
.warn { color:var(--warn); }
.tiles { display:grid; grid-template-columns:repeat(auto-fit, minmax(200px, 1fr)); gap:12px; margin:20px 0; }
.tile { background:var(--card); border:1px solid var(--line); border-radius:10px; padding:12px 14px; }
.tile b { display:block; font-size:24px; font-variant-numeric:tabular-nums; }
.scroll { overflow-x:auto; background:var(--card); border:1px solid var(--line); border-radius:10px; }
table { border-collapse:collapse; width:100%; min-width:760px; font-variant-numeric:tabular-nums; }
th, td { padding:8px 10px; border-bottom:1px solid var(--line); text-align:right; white-space:nowrap; }
th[scope="row"], thead th:first-child { text-align:left; }
thead th { font-size:13px; color:var(--muted); font-weight:600; }
td.code { font-weight:600; }
.bar { display:inline-block; vertical-align:middle; width:90px; height:8px; margin-left:8px; background:var(--line); border-radius:4px; overflow:hidden; }
.bar span { display:block; height:100%; background:var(--accent); }
ul { padding-left:18px; }
)css";

constexpr const char* kNotes = R"html(<li>非公開リポは名前を伏せ、 月ごとに 「非公開リポ」 としてまとめる。</li>
<li>変更行 = 追加行 + 削除行。 GitHub のコミット検索で本人の識別子に当たった、 merge 以外のコミットを数える (既定ブランチに載ったものだけ)。</li>
<li>「コード」 はソース拡張子のファイルに限り、 node_modules・dist・build・vendor・third_party・generated 等とロックファイルを除く。 「全ファイル」 は除外なし。</li>
<li>週平均 = 月合計 ÷ (その月の日数 ÷ 7)。 上部の週平均は選んだ月の合計 ÷ (総日数 ÷ 7)、 月平均は選んだ月数で割った値。</li>
)html";

std::string escape(std::string_view text) {
	std::string out;
	for (const char c : text) {
		switch (c) {
		case '&': out += "&amp;"; break;
		case '<': out += "&lt;"; break;
		case '>': out += "&gt;"; break;
		case '"': out += "&quot;"; break;
		case '\'': out += "&#39;"; break;
		default: out += c;
		}
	}
	return out;
}

//3 桁ごとの区切りと、あれば小数 1 桁
std::string show(double value) {
	constexpr std::size_t kGroup = 3;
	constexpr std::string_view kNoFraction = ".0";
	std::string text = lapilli::js_math::js_to_fixed(value, 1);
	if (text.ends_with(kNoFraction)) text.resize(text.size() - kNoFraction.size());
	const std::size_t digits = std::min(text.find('.'), text.size());
	for (std::size_t at = digits; at > kGroup; at -= kGroup) text.insert(at - kGroup, ",");
	return text;
}

std::string show(const Json& value) {
	return show(value.as_number());
}

std::string cell(const std::string& text, const char* kind = nullptr) {
	return std::string("<td") + (kind ? std::string(" class=\"") + kind + "\"" : "") + ">" + text + "</td>\n";
}

std::string bar(double value, double max) {
	const double percent = max > 0 ? std::clamp(value / max * 100, 0.0, 100.0) : 0;
	return "<span class=\"bar\"><span style=\"width:" + lapilli::js_math::js_to_fixed(percent, 1) + "%\"></span></span>";
}

std::string month_row(const Json& month, double max_code) {
	return "<tr>\n<th scope=\"row\">" + escape(month.at("month").as_string()) + "</th>\n"
		+ cell(show(month.at("commits"))) + cell(show(month.at("repos")))
		+ cell(show(month.at("codeChanged")) + bar(month.at("codeChanged").as_number(), max_code), "code")
		+ cell(show(month.at("weeklyAvgCodeChanged")), "code")
		+ cell("+" + show(month.at("codeAdditions")) + " / −" + show(month.at("codeDeletions")))
		+ cell(show(month.at("changed")), "muted") + cell(show(month.at("weeklyAvgChanged")), "muted") + "</tr>";
}

std::string muted(const std::string& text) {
	return " <span class=\"muted\">" + text + "</span>";
}

template <class Items, class Show>
std::string join(const Items& items, const char* separator, Show show_one) {
	std::string out;
	bool is_first = true;
	for (const auto& item : items) {
		if (!is_first) out += separator;
		is_first = false;
		out += show_one(item);
	}
	return out;
}

std::string repo_line(const Json& month, const std::set<std::string>& private_repos) {
	const std::string start = "<li><b>" + escape(month.at("month").as_string()) + "</b>";
	const Json::Array& repos = month.at("topRepos").items();
	if (repos.empty()) return start + muted("コミットなし") + "</li>";
	std::vector<std::string> parts;
	std::size_t hidden = 0;
	double hidden_lines = 0;
	for (const Json& repo : repos) {
		if (private_repos.contains(repo.at("repo").as_string())) {
			++hidden;
			hidden_lines += repo.at("codeChanged").as_number();
		} else {
			parts.push_back(escape(repo.at("repo").as_string()) + muted(show(repo.at("codeChanged"))));
		}
	}
	if (hidden > 0) parts.push_back("非公開リポ (" + std::to_string(hidden) + " 件)" + muted(show(hidden_lines)));
	const Json& truncated = month.at("truncatedCommits");
	const std::string note = truncated.as_number() > 0 ? " <span class=\"warn\">(ファイル数上限で下限値: " + truncated.dump() + " 件)</span>" : "";
	return start + " " + join(parts, "、", [](const std::string& part) { return part; }) + note + "</li>";
}

std::string tile(const char* label, const Json& value) {
	return std::string("<div class=\"tile\"><span class=\"muted\">") + label + "</span><b>" + show(value) + " 行</b></div>\n";
}

std::string overflow_note(const std::vector<std::string>& days) {
	if (days.empty()) return "";
	return "<p class=\"warn\">検索上限 (1 日 1000 件) を超えた日があり、 取りこぼしがあります: " + join(days, "、", escape) + "</p>";
}

}

std::string render_html(const Json& report, const RenderOptions& options) {
	const Json::Array& months = report.at("months").items();
	double max_code = 0;
	for (const Json& month : months) max_code = std::max(max_code, month.at("codeChanged").as_number());
	const std::string authors = join(report.at("authors").items(), "、", [](const Json& author) {
		return (author.at("kind") == Json("login") ? "@" : "") + escape(author.at("value").as_string());
	});
	return std::string("<!doctype html>\n<html lang=\"ja\">\n<head>\n<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<title>コード変更量</title>\n<style>\n") + kStyle
		+ "</style>\n</head>\n<body>\n<main>\n<h1>コード変更量 (GitHub 上のコミット)</h1>\n<p class=\"muted\">対象: " + authors + " ／ 生成: " + escape(report.at("generatedAt").as_string())
		+ " ／ 月の境界: " + escape(report.at("timeZone").as_string()) + "</p>\n" + overflow_note(options.overflow_days) + "\n<div class=\"tiles\">\n"
		+ tile("月平均 (コード)", report.at("monthlyAvgCodeChanged")) + tile("週平均 (コード)", report.at("weeklyAvgCodeChanged"))
		+ tile("月平均 (全ファイル)", report.at("monthlyAvgChanged")) + tile("週平均 (全ファイル)", report.at("weeklyAvgChanged"))
		+ "</div>\n<div class=\"scroll\">\n<table>\n<thead><tr><th>月</th><th>コミット</th><th>リポ</th><th>コード変更行</th><th>週平均</th><th>追加 / 削除</th><th>全ファイル</th><th>全ファイル週平均</th></tr></thead>\n<tbody>\n"
		+ join(months, "\n", [&](const Json& month) { return month_row(month, max_code); })
		+ "\n</tbody>\n</table>\n</div>\n<h2>月ごとの主なリポ (コード変更行)</h2>\n<ul>\n"
		+ join(months, "\n", [&](const Json& month) { return repo_line(month, options.private_repos); })
		+ "\n</ul>\n<h2>数え方</h2>\n<ul>\n" + kNotes + "</ul>\n</main>\n</body>\n</html>\n";
}

}
