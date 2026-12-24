// Domain: web-frontend
#include "ui/form.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include <lorica/input_budget.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"

namespace memoria::server::ui {

using portus::Json;

namespace {

constexpr std::size_t kMaxParts = 64;
constexpr std::size_t kMaxFieldBytes = 1024 * 1024;

std::string with_plain_line_breaks(std::string_view text) {
	std::string out;
	out.reserve(text.size());
	for (std::size_t at = 0; at < text.size(); ++at) {
		if (text[at] == '\r' && at + 1 < text.size() && text[at + 1] == '\n') continue;
		out += text[at];
	}
	return out;
}

portus::MultipartForm read_multipart(const portus::RequestContext& ctx) {
	portus::MultipartLimits limits;
	limits.max_body_bytes = ctx.body.size();		//本文の大きさは、経路の上限でもう断ってある
	limits.max_file_bytes = ctx.body.size();
	limits.max_parts = kMaxParts;
	limits.max_field_bytes = kMaxFieldBytes;
	lorica::input_budget budget(lorica::budget_limits{ 2 * ctx.body.size() + kMaxFieldBytes, kMaxParts, 8 * kMaxParts, 0 });
	portus::MultipartResult result = portus::parse_multipart_form_data(ctx.headers.get("content-type"), ctx.body, limits, budget);
	if (!result.ok()) throw std::invalid_argument("the form could not be read");
	return std::move(result.form);
}

}

Form::Form(const portus::RequestContext& ctx) {
	const std::string type = portus::to_lower(ctx.headers.get("content-type"));
	if (type.starts_with("multipart/form-data")) {
		const portus::MultipartForm form = read_multipart(ctx);
		for (const auto& [name, value] : form.fields) fields_.emplace_back(name, portus::utf8_decode_lossy(value, false));
		for (const auto& [name, file] : form.files) {
			//選ばずに送ると、名前の無い空のファイルが届く
			if (!file.filename.empty()) files_.emplace_back(name, ctx.body.substr(file.offset, file.length));
		}
	} else if (type.starts_with("application/x-www-form-urlencoded") || ctx.body.empty()) {
		fields_ = lapilli::url::parse_query(ctx.body);
	} else {
		throw std::invalid_argument("the form could not be read");
	}
	for (auto& [name, value] : fields_) value = with_plain_line_breaks(value);
}

std::string Form::text(std::string_view name) const {
	return lapilli::url::query_get(fields_, name).value_or("");
}

std::string Form::trimmed(std::string_view name) const {
	return std::string(portus::ecma_trim(text(name)));
}

std::optional<double> Form::number(std::string_view name) const {
	const std::string written = trimmed(name);
	if (written.empty()) return std::nullopt;
	const double value = js::to_number(Json(written));
	return std::isfinite(value) ? std::optional(value) : std::nullopt;
}

bool Form::has(std::string_view name) const {
	return std::ranges::any_of(fields_, [name](const auto& field) { return field.first == name; });
}

std::vector<std::string> Form::all(std::string_view name) const {
	return lapilli::url::query_get_all(fields_, name);
}

std::optional<std::string> Form::file(std::string_view name) const {
	const auto found = std::ranges::find_if(files_, [name](const auto& file) { return file.first == name; });
	return found == files_.end() ? std::nullopt : std::optional(found->second);
}

Json Form::text_or_null(std::string_view name) const {
	std::string value = trimmed(name);
	return value.empty() ? Json() : Json(std::move(value));
}

Json Form::number_or_null(std::string_view name) const {
	const std::optional<double> value = number(name);
	return value ? Json(*value) : Json();
}

Json comma_list(std::string_view text) {
	Json out = Json::array();
	for (const std::string& item : portus::split(text, ',')) {
		if (const std::string_view name = portus::ecma_trim(item); !name.empty()) out.push_back(name);
	}
	return out;
}

}
