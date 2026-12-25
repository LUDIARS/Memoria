// Domain: web-frontend
#include "ui/screens.hpp"

#include <stdexcept>
#include <string_view>
#include <utility>

#include "error_log/routes.hpp"
#include "http/scoped_access.hpp"
#include "ui/parts.hpp"
#include "ui/tab_list.hpp"

namespace memoria::server::ui {

using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kBadRequest = 400;
constexpr Flag needs_key{ "data-needs-key" };

//"/ui/dig/3" → "dig"
const Tab* tab_of(const RequestContext& ctx) {
	constexpr std::string_view kRoot = "/ui/";
	if (!ctx.path.starts_with(kRoot)) return nullptr;
	const std::string_view rest = std::string_view(ctx.path).substr(kRoot.size());
	return find_tab(rest.substr(0, rest.find('/')));
}

Reply failure_page(const Visit& visit, int status, const std::string& reason) {
	const Tab* const tab = tab_of(visit.request());
	const std::string address = visit.opened_from(tab ? home_of(*tab) : "/ui/");
	return visit.show({
		.tab = tab ? tab->id : "", .title = "できませんでした",
		//ui.js は id で理由を拾い、画面はそのままにして帯に出す。data-needs-key があれば、鍵を尋ねて送り直す
		.body = html(R"(<section class="panel"><h2>できませんでした</h2><p {} id="failure" class="failure">{}</p><p><a href="{}">戻る</a></p></section>)",
			needs_key(reason == http::refusal_of(http::Scope::bookmark)), reason, Link(address)),
		.status = status,
	});
}

Reply confirmation_page(const Visit& visit, const Form& form) {
	const Tab* const tab = tab_of(visit.request());
	Html kept = hidden_field(kOpenedFromField, visit.opened_from(tab ? home_of(*tab) : "/ui/"));
	for (const auto& [name, value] : form.fields()) {
		if (name != kConfirmField && name != kOpenedFromField) kept += hidden_field(name, value);
	}
	return visit.show({
		.tab = tab ? tab->id : "", .title = "確かめ",
		.body = html(R"(<form class="panel" method="post" action="{}"><p>{}</p>{}<div class="actions"><button class="danger">はい</button></div></form>)",
			Link(visit.request().target), form.text(kConfirmField), kept),
	});
}

Reply run(const Api& api, const Screens::Handler& handler, RequestContext& ctx, bool is_action) {
	Visit visit(api, ctx);
	try {
		if (is_action && !visit.form().text(kConfirmField).empty()) return confirmation_page(visit, visit.form());
		return handler(visit);
	} catch (const Refused& refused) {
		ctx.state.set(std::string(error_log::kAlreadyRecorded), true);
		return failure_page(visit, refused.status(), refused.what());
	} catch (const std::invalid_argument& error) {
		return failure_page(visit, kBadRequest, error.what());
	}
}

}

portus::Handler Screens::handled(Handler handler, bool is_action) const {
	return [api = api_, late = late_, handler = std::move(handler), is_action](RequestContext& ctx) {
		if (!late || !ctx.headers.find(kLateHeader)) return run(*api, handler, ctx, is_action);
		return late->give(ctx, [api, handler, is_action](RequestContext& own) { return run(*api, handler, own, is_action); });
	};
}

void Screens::show(const std::string& path, Handler handler) {
	routes_.emplace_back("GET", path, handled(std::move(handler), false));
}

void Screens::act(const std::string& path, Handler handler, std::size_t max_body_bytes) {
	portus::RouteDef route("POST", path, handled(std::move(handler), true));
	if (max_body_bytes > 0) route.with_body_limit(max_body_bytes);
	routes_.push_back(std::move(route));
}

}
