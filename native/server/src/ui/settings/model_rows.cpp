// Domain: web-frontend
#include "ui/settings/model_rows.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <string_view>

namespace memoria::server::ui {

using portus::Json;

namespace {

//ここに無い仕事は、API の名前のまま出す。空のものは、C++ 版では使わないので出さない (計画書の 7 章)
const std::map<std::string_view, std::string_view>& task_labels() {
	static const std::map<std::string_view, std::string_view> kLabels = {
		{ "summarize", "📚 ブックマークの要約" }, { "dig", "🔎 ディグ (検索結果の分析)" }, { "dig_preview", "🔎 ディグ (題名と概要の下見)" },
		{ "cloud_extract", "🌐 ワードクラウド (語の抜き出し)" }, { "cloud_validate", "🌐 ワードクラウド (語の確かめ)" }, { "domain_classify", "🏷 ドメイン辞書 (サイトの分類)" },
		{ "page_summary", "🔖 開いたページの要約" }, { "diary_work", "📓 日記 (作業内容)" }, { "diary_highlights", "📓 日記 (ハイライト)" }, { "diary_weekly", "📓 日記 (週報)" },
		{ "meal_vision", "🍽 食事の写真の解析" }, { "meal_calorie", "🍽 食事のカロリーの推定" }, { "app_classify", "💻 アプリの分類" },
		{ "recommendation_agent", "✨ おすすめ (候補の抜き出し)" }, { "recommendation_synthesize", "✨ おすすめ (まとめ)" }, { "endpoint_identify", "🛡 通信の記録 (相手の見立て)" },
		{ "discord_route", "💬 Discord (発言の振り分け)" }, { "rss_score", "📰 ニュース (採点)" }, { "rss_summarize", "📰 ニュース (要約)" }, { "rss_digest", "📰 ニュース (まとめ)" },
		{ "weather_rain_verify", "🌤 天気 (雨の確かめ)" }, { "weather_likely_place", "🌤 天気 (行きそうな場所)" }, { "article_topics", "🤖 AI 記事 (題材選び)" },
		{ "article_write", "🤖 AI 記事 (本文)" }, { "article_tags", "🤖 AI 記事 (札)" }, { "ai_advice", "💡 AI アドバイス" }, { "release_extract", "🔄 更新クローラー (版の読み取り)" },
		{ "release_summarize", "🔄 更新クローラー (要約)" }, { "book_suggest", "📚 本 (薦める本)" }, { "book_bib_lookup", "📚 本 (書誌探し)" }, { "plugin_llm", "🧩 ユーザーアプリ" },
		{ "task_review", "" }, { "task_triage", "" },
	};
	return kLabels;
}

std::string_view label_of(const std::string& task) {
	const auto found = task_labels().find(task);
	return found == task_labels().end() ? std::string_view(task) : found->second;
}

bool has_model(const Json& llm, const std::string& provider, const std::string& model) {
	return std::ranges::any_of(llm.at("provider_models").at(provider).items(), [&](const Json& known) { return known.at("id").as_string() == model; });
}

Html provider_options(const Json& llm, const std::string& chosen) {
	Html out;
	for (const Json& provider : llm.at("providers").items()) {
		out += html(R"(<option value="{}" {}>{}</option>)", provider.at("key").as_string(), selected(provider.at("key").as_string() == chosen), provider.at("label").as_string());
	}
	return out;
}

//LLM ごとにまとめて全部を出し、選んだ LLM のものだけを settings.js が残す
Html model_options(const Json& llm, const std::string& provider, const std::string& model) {
	Html out = html(R"(<option value="">既定のモデル</option>)");
	if (!model.empty() && !has_model(llm, provider, model)) out += html(R"(<option value="{}" selected>{}</option>)", model, model);
	for (const Json& group : llm.at("providers").items()) {
		const std::string& key = group.at("key").as_string();
		Html items;
		for (const Json& known : llm.at("provider_models").at(key).items()) {
			const std::string& id = known.at("id").as_string();
			items += html(R"(<option value="{}" {}>{}</option>)", id, selected(key == provider && id == model), known.at("label").as_string());
		}
		if (!items.empty()) out += html(R"(<optgroup label="{}" data-provider="{}">{}</optgroup>)", group.at("label").as_string(), key, items);
	}
	return out;
}

}

Html model_rows(const Json& llm) {
	Html rows;
	for (const Json& item : llm.at("tasks").items()) {
		const std::string& task = item.as_string();
		const std::string_view label = label_of(task);
		if (label.empty()) continue;
		const Json& choice = llm.at("config").at("tasks").at(task);
		const std::string& provider = choice.at("provider").as_string();
		const std::string provider_name = "provider." + task;
		rows += html(R"(<li><span>{}</span><select name="{}" aria-label="{} の LLM">{}</select><select name="model.{}" data-models-of="{}" aria-label="{} のモデル">{}</select></li>)",
			label, provider_name, label, provider_options(llm, provider), task, provider_name, label, model_options(llm, provider, choice.at("model").as_string()));
	}
	return html(R"(<ul class="model-rows">{}</ul>)", rows);
}

Json chosen_models(const Form& form, const Json& llm) {
	Json tasks = Json::object();
	for (const Json& item : llm.at("tasks").items()) {
		const std::string& task = item.as_string();
		const std::string provider = form.text("provider." + task);
		if (provider.empty()) continue;
		std::string model = form.text("model." + task);
		const Json& now = llm.at("config").at("tasks").at(task);
		const bool is_unchanged = now.at("provider").as_string() == provider && now.at("model").as_string() == model;
		if (!is_unchanged && !has_model(llm, provider, model)) model.clear();
		tasks.set(task, Json::object({ { "provider", provider }, { "model", model } }));
	}
	return tasks;
}

}
