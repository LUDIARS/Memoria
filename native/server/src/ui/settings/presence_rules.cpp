// Domain: web-frontend
#include "ui/settings/presence_rules.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>

#include "ui/address.hpp"
#include "ui/parts.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui::presence_screen {

using portus::Json;

namespace {

constexpr const char* kDefaultChannel = "announce";
constexpr const char* kEveryCategory = "all";
constexpr std::array kEvents = std::to_array<Choice>({ { "approach", "家の近くに来た" }, { "arrive", "家に着いた" }, { "depart", "家を出た" } });
constexpr std::array kDeadlines = std::to_array<Choice>({ { "all", "全部" }, { "due_today_or_overdue", "今日が締切か、過ぎたものだけ" } });

Json new_rule() {
	return Json::object({
		{ "id", "" }, { "name", "出発したら買い物" }, { "enabled", true }, { "event", "depart" }, { "message", "" }, { "includeTasks", true },
		{ "filter", Json::object({ { "categories", Json::array({ "買い物" }) }, { "deadline", "all" } }) }, { "sendWhenEmpty", false }, { "destinations", Json::array({ Json::object({ { "kind", "line" } }) }) },
	});
}

std::string joined(const Json& names) {
	std::string out;
	for (const Json& name : names.items()) out += (out.empty() ? "" : ", ") + name.as_string();
	return out;
}

const Json* destination(const Json& rule, std::string_view kind) {
	const auto& items = rule.at("destinations").items();
	const auto found = std::ranges::find_if(items, [&](const Json& item) { return item.at("kind").as_string() == kind; });
	return found == items.end() ? nullptr : &*found;
}

Html channel_options(const Json& channels, const std::string& chosen) {
	Html out;
	for (const Json& channel : channels.items()) out += html(R"(<option value="{}" {}>#{}</option>)", channel.as_string(), selected(channel.as_string() == chosen), channel.as_string());
	return out;
}

Html category_hints(const Json& categories) {
	Html out;
	for (const Json& category : categories.items()) out += html(R"(<option value="{}"></option>)", category.as_string());
	return html(R"(<datalist id="task-categories"><option value="all"></option>{}</datalist>)", out);
}

Html task_fields(const Json& rule) {
	const Json& filter = rule.at("filter");
	return html(R"(<fieldset class="switches"><legend>添えるタスク</legend>{}<div class="fields"><label class="field">分類 (, で区切る。all は全部)<input type="text" name="categories" value="{}" placeholder="all" list="task-categories"></label>
<label class="field">期限<select name="deadline">{}</select></label></div>{}</fieldset>)",
		check_field("includeTasks", "条件に合うタスクを添える", rule.at("includeTasks").as_bool()), joined(filter.at("categories")), choices(kDeadlines, filter.at("deadline").as_string()),
		check_field("sendWhenEmpty", "当てはまるタスクが無くても送る", rule.at("sendWhenEmpty").as_bool()));
}

Html destination_fields(const Json& rule, const Json& channels) {
	const Json* const discord = destination(rule, "discord");
	return html(R"(<fieldset class="switches"><legend>送り先</legend><div class="toolbar">{}{}<select name="channel" aria-label="Discord のチャンネル">{}</select></div></fieldset>)",
		check_field("line", "LINE", destination(rule, "line") != nullptr), check_field("discord", "Discord", discord != nullptr),
		channel_options(channels, discord ? discord->at("channel").as_string() : kDefaultChannel));
}

//1 つを保存したとき、ほかの決まりの書きかけが消えないよう、その行だけを差し替える
std::string item_id(const Json& rule) {
	return "rule-" + rule.at("id").as_string();
}

Html rule_form(const Json& rule, const Json& choices_from_api) {
	const std::string& id = rule.at("id").as_string();
	const std::string& event = rule.at("event").as_string();
	const std::string& usual = choices_from_api.at("defaultMessages").at(event).as_string();
	const Html fields = html(R"(<div class="fields">{}<label class="field">きっかけ<select name="event">{}</select></label></div>{}{}{}{})",
		text_field({ .name = "name", .label = "名前", .value = rule.at("name").as_string(), .placeholder = "出発したら買い物" }), choices(kEvents, event), check_field("enabled", "この知らせを使う", rule.at("enabled").as_bool()),
		text_field({ .name = "message", .label = "一言 (空なら、決まった文)", .value = rule.at("message").as_string(), .placeholder = usual }), task_fields(rule), destination_fields(rule, choices_from_api.at("channels")));
	return html(R"(<form class="foundation-form" method="post" action="{}" data-part="{}">{}{}<div class="actions"><button data-while="保存中…">保存</button><button class="ghost" formaction="{}" data-while="送っています…">保存して、試しに送る</button></div></form>)",
		Link(std::string(kPath) + "/rules/save"), id.empty() ? "presence-rules" : item_id(rule), hidden_field("id", id), fields, Link(std::string(kPath) + "/rules/test"));
}

std::string where(const Json& rule) {
	const Json* const discord = destination(rule, "discord");
	std::string out = destination(rule, "line") ? "LINE" : "";
	if (discord) out += (out.empty() ? "Discord #" : "・Discord #") + discord->at("channel").as_string();
	return out.empty() ? "送り先なし" : out;
}

Html rule_item(const Json& rule, const Json& choices_from_api) {
	const auto event = std::ranges::find(kEvents, std::string_view(rule.at("event").as_string()), &Choice::value);
	return html(R"(<li id="{}"><details class="rule"><summary>{} <b>{}</b> <span class="muted">{} → {}</span></summary>{}{}</details></li>)",
		item_id(rule), rule.at("enabled").as_bool() ? badge("入", "good") : badge("切"), rule.at("name").as_string(), event == kEvents.end() ? std::string_view() : event->label, where(rule), rule_form(rule, choices_from_api),
		action_button({ .action = std::string(kPath) + "/rules/remove", .label = "この知らせを消す", .style = "danger small", .question = "「" + rule.at("name").as_string() + "」を消しますか？", .fields = { { "id", rule.at("id").as_string() } }, .part = "presence-rules" }));
}

}

Html rules_panel(const Json& presence, bool adds) {
	const Json& from_api = presence.at("choices");
	Html items;
	for (const Json& rule : presence.at("rules").items()) items += rule_item(rule, from_api);
	const Html nothing = items.empty() && !adds ? empty_note("まだ知らせはありません。「＋ 知らせを足す」で作ります。") : Html();
	const Html more = adds ? html(R"(<div class="rule-new"><h3>新しい知らせ</h3>{}<a class="button ghost" href="{}" data-part="presence-rules">やめる</a></div>)", rule_form(new_rule(), from_api), Link(kPath))
		: html(R"(<div class="actions"><a class="button" href="{}" data-part="presence-rules">＋ 知らせを足す</a></div>)", Link(address(kPath, { { "add", "1" } })));
	return html(R"(<section id="presence-rules" class="panel"><h2>🔔 知らせ</h2>{}<ul class="rows">{}</ul>{}{}</section>)", nothing, items, more, category_hints(from_api.at("categories")));
}

Json rule_from(const Form& form, const std::string& id) {
	Json categories = comma_list(form.text("categories"));
	if (categories.items().empty()) categories.push_back(kEveryCategory);
	Json destinations = Json::array();
	if (form.has("discord")) {
		const std::string channel = form.text("channel");
		destinations.push_back(Json::object({ { "kind", "discord" }, { "channel", channel.empty() ? kDefaultChannel : channel } }));
	}
	if (form.has("line")) destinations.push_back(Json::object({ { "kind", "line" } }));
	return Json::object({
		{ "id", id }, { "name", form.text("name") }, { "enabled", form.has("enabled") }, { "event", form.text("event") }, { "message", form.text("message") }, { "includeTasks", form.has("includeTasks") },
		{ "filter", Json::object({ { "categories", std::move(categories) }, { "deadline", form.text("deadline") } }) }, { "sendWhenEmpty", form.has("sendWhenEmpty") }, { "destinations", std::move(destinations) },
	});
}

Json with_rule(const Json& rules, const std::string& id, const Json& rule) {
	Json out = Json::array();
	bool is_found = false;
	for (const Json& known : rules.items()) {
		const bool is_it = !id.empty() && known.at("id").as_string() == id;
		is_found = is_found || is_it;
		if (!is_it) out.push_back(known);
		else if (!rule.is_null()) out.push_back(rule);
	}
	if (id.empty() && !rule.is_null()) out.push_back(rule);
	else if (!is_found) throw std::invalid_argument("この知らせは、もうありません。画面を開き直してください");
	return out;
}

}
