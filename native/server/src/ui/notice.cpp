// Domain: web-frontend
#include "ui/notice.hpp"

#include <cstddef>
#include <string_view>

#include <lapilli/url.hpp>
#include <portus/util.hpp>

#include "js/text.hpp"

namespace memoria::server::ui {

namespace {

constexpr std::string_view kName = "memoria-notice=";
constexpr std::string_view kScope = "; Path=/ui; HttpOnly; SameSite=Strict; Max-Age=";
constexpr std::string_view kLifeSeconds = "60";
constexpr std::size_t kMaxUnits = 300;		//クッキーは 4 KB まで

//値の先頭の 1 文字
constexpr char kPlain = 'i';
constexpr char kWarning = 'w';

}

std::optional<Notice> read_notice(const portus::RequestContext& ctx) {
	for (const std::string& item : portus::split(ctx.headers.get("cookie"), ';')) {
		const std::string_view cookie = portus::trim(item);
		if (!cookie.starts_with(kName)) continue;
		const std::optional<std::string> value = lapilli::url::decode_uri_component(cookie.substr(kName.size()));
		if (value && value->size() > 1) return Notice{ js::slice_units(std::string_view(*value).substr(1), kMaxUnits), value->front() == kWarning };
	}
	return std::nullopt;
}

std::string notice_cookie(const Notice& notice) {
	const std::string value = (notice.is_warning ? kWarning : kPlain) + js::slice_units(notice.text, kMaxUnits);
	return std::string(kName) + lapilli::url::encode_uri_component(value) + std::string(kScope) + std::string(kLifeSeconds);
}

std::string expired_notice_cookie() {
	return std::string(kName) + std::string(kScope) + "0";
}

Html notice_area(const std::optional<Notice>& notice) {
	Html text;
	if (notice) text = html(R"(<p class="{}">{}</p>)", notice->is_warning ? "notice warning" : "notice", notice->text);
	return html(R"(<div id="notices" class="notices" role="status" aria-live="polite">{}</div>)", text);
}

}
