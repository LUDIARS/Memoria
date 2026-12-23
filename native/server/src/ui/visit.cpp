#include "ui/visit.hpp"

#include <utility>

#include "http/reply.hpp"
#include "ui/address.hpp"
#include "ui/frame.hpp"
#include "ui/notice.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr int kSeeOther = 303;
constexpr int kNotFound = 404;

}

const Form& Visit::form() {
	if (!form_) form_.emplace(ctx_);
	return *form_;
}

Reply Visit::call(const std::string& method, const std::string& address, const std::optional<Json>& body) const {
	return api_.call(ctx_, method, address, body ? std::optional(ApiBody{ body->dump(), "application/json" }) : std::nullopt);
}

Json Visit::get(const std::string& address) const {
	return accepted_json(call("GET", address));
}

std::optional<Json> Visit::find(const std::string& address) const {
	const Reply reply = call("GET", address);
	return reply.status == kNotFound ? std::nullopt : std::optional(accepted_json(reply));
}

Json Visit::send(const std::string& method, const std::string& address, const std::optional<Json>& body) const {
	return accepted_json(call(method, address, body));
}

Reply Visit::show(const Page& page) const {
	return framed(*this, page);
}

Reply Visit::go(const std::string& address, const std::string& notice) const {
	Reply reply = http::text_reply("", kSeeOther);
	http::set_header(reply, "location", address);
	if (!notice.empty()) http::set_header(reply, "set-cookie", notice_cookie({ notice }));
	return reply;
}

Reply Visit::back(const std::string& fallback, const std::string& notice) const {
	const std::string opened = ui_address_in(ctx_.headers.get("referer"), ctx_.headers.get("host"));
	return go(opened.empty() ? fallback : opened, notice);
}

}
