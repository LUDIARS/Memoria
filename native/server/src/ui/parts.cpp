// Domain: web-frontend
#include "ui/parts.hpp"

#include "ui/format.hpp"

namespace memoria::server::ui {

Html hidden_field(std::string_view name, std::string_view value) {
	return html(R"(<input type="hidden" name="{}" value="{}">)", name, value);
}

Html confirm_field(std::string_view question) {
	return hidden_field(kConfirmField, question);
}

Html action_button(const Button& button) {
	Html fields = button.question.empty() ? Html() : confirm_field(button.question);
	for (const auto& [name, value] : button.fields) fields += hidden_field(name, value);
	const Html face = button.waiting.empty() ? html(R"(<button class="{}">{}</button>)", button.style, button.label)
		: html(R"(<button class="{}" data-while="{}">{}</button>)", button.style, button.waiting, button.label);
	return html(R"(<form class="inline" method="post" action="{}" data-part="{}">{}{}</form>)", Link(button.action), button.part, fields, face);
}

Html choices(std::span<const Choice> items, std::string_view chosen) {
	Html out;
	for (const Choice& item : items) out += html(R"(<option value="{}" {}>{}</option>)", item.value, selected(item.value == chosen), item.label);
	return out;
}

Html empty_note(std::string_view text) {
	return html(R"(<p class="empty">{}</p>)", text);
}

Html badge(std::string_view text, std::string_view style) {
	return html(R"(<span class="badge {}">{}</span>)", style, text);
}

Html detail_panel(std::string_view title, const std::string& close, const Html& body) {
	return html(R"(<div class="detail-head"><h2>{}</h2><a class="close" href="{}" data-part="detail" data-close aria-label="閉じる">×</a></div>{})", title, Link(close), body);
}

Html popup_box(std::string_view title, const std::string& close, const Html& body) {
	return html(R"(<section class="popup-box" role="dialog" aria-label="{}"><div class="detail-head"><h2>{}</h2><a class="close" href="{}" data-dismiss aria-label="閉じる">×</a></div>{}</section>)", title, title, Link(close), body);
}

Html more_bar(const More& more) {
	const bool has_more = more.shown < more.total;
	const std::size_t left = has_more ? more.total - more.shown : 0;
	const Html link = has_more ? html(R"(<a class="button ghost" href="{}" data-append="{}">もっと表示 (残り {} 件)</a>)", Link(more.next), more.list, left) : Html();
	const Html count = more.total > 0 ? html(R"(<span class="muted">{} / {} 件表示中</span>)", has_more ? more.shown : more.total, more.total) : Html();
	return html(R"(<div id="{}-more" class="more-bar">{}{}</div>)", more.list, count, link);
}

Html day_bar(const std::string& path, std::string_view date, std::string_view part) {
	const std::string before = address(path, { { "date", shifted_day(date, -1) } });
	const std::string after = address(path, { { "date", shifted_day(date, 1) } });
	if (!part.empty()) {
		return html(R"(<form class="day-bar" method="get" action="{}" data-auto data-part="{}">
<a class="button ghost" href="{}" data-part="{}" title="前日">◀</a><input type="date" name="date" value="{}" aria-label="日付"><a class="button ghost" href="{}" data-part="{}" title="翌日">▶</a><a class="button ghost" href="{}" data-part="{}">今日</a></form>)",
			Link(path), part, Link(before), part, date, Link(after), part, Link(path), part);
	}
	return html(R"(<form class="day-bar" method="get" action="{}" data-auto>
<a class="button ghost" href="{}" title="前日">◀</a><input type="date" name="date" value="{}"><a class="button ghost" href="{}" title="翌日">▶</a><a class="button ghost" href="{}">今日</a></form>)",
		Link(path), Link(before), date, Link(after), Link(path));
}

}
