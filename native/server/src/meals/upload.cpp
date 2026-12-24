// Domain: environment-sensing
#include "meals/upload.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <lapilli/sqlite.hpp>
#include <lorica/input_budget.hpp>
#include <portus/http_multipart.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "js/date_parse.hpp"
#include "meals/input.hpp"
#include "meals/store.hpp"
#include "photo_meta/photo_meta.hpp"

namespace memoria::server::meals {

using portus::Json;
using portus::MultipartStatus;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxPhotoBytes = 12 * 1024 * 1024;
constexpr portus::MultipartLimits kFormLimits{
	.max_body_bytes = kMaxUploadBytes, .max_parts = 32, .max_part_header_bytes = 8 * 1024, .max_field_bytes = 1024 * 1024, .max_file_bytes = kMaxUploadBytes,
};

struct Form {
	portus::MultipartForm parts;
	std::string_view photo_bytes;
	portus::MultipartFile photo;
};

bool is_url_encoded(std::string_view content_type) {
	const std::string_view type = content_type.substr(0, content_type.find(';'));
	return portus::to_lower(portus::ecma_trim(type)) == "application/x-www-form-urlencoded";
}

//読めなければ refusal に断る応答を入れる
std::optional<Form> read_form(const RequestContext& ctx, Reply& refusal) {
	const std::string content_type = ctx.headers.combined("content-type").value_or("");
	lorica::input_budget budget(lorica::budget_limits{ 2 * kMaxUploadBytes, kFormLimits.max_parts, 8 * kFormLimits.max_parts, 0 });
	portus::MultipartResult read = portus::parse_multipart_form_data(content_type, ctx.body, kFormLimits, budget);
	switch (read.status) {
	case MultipartStatus::ok: break;
	case MultipartStatus::not_multipart:
	case MultipartStatus::invalid_boundary:
	case MultipartStatus::malformed:
		//ふつうのフォームは読めるが、写真は入らない
		refusal = http::error_reply(is_url_encoded(content_type) ? "photo (File) required" : "multipart/form-data required", 400);
		return std::nullopt;
	default: refusal = http::payload_too_large_reply(); return std::nullopt;
	}
	const auto photo = read.form.files.find("photo");
	if (photo == read.form.files.end()) {
		refusal = http::error_reply("photo (File) required", 400);
	} else if (photo->second.length == 0) {
		refusal = http::error_reply("empty photo", 400);
	} else if (photo->second.length > kMaxPhotoBytes) {
		refusal = http::error_reply("photo too large (max " + std::to_string(kMaxPhotoBytes) + " bytes)", 413);
	} else {
		const portus::MultipartFile file = photo->second;
		return Form{ std::move(read.form), std::string_view(ctx.body).substr(file.offset, file.length), file };
	}
	return std::nullopt;
}

//String(form.get(name) ?? '').trim()。空なら nullopt
std::optional<std::string> field(const Form& form, const std::string& name) {
	if (form.parts.files.contains(name)) return "[object File]";
	const auto found = form.parts.fields.find(name);
	return found == form.parts.fields.end() ? std::nullopt : non_empty(portus::utf8_decode_lossy(found->second));
}

std::optional<double> number_field(const Form& form, const std::string& name) {
	const std::optional<std::string> text = field(form, name);
	const std::optional<double> number = text ? portus::js_number(*text) : std::nullopt;
	return number && std::isfinite(*number) ? number : std::nullopt;
}

std::optional<Point> point_of(const std::optional<double>& lat, const std::optional<double>& lon) {
	return lat && lon ? std::optional(Point{ *lat, *lon }) : std::nullopt;
}

struct EatenAt {
	std::int64_t at_ms = 0;
	const char* source = "manual";
};

EatenAt eaten_at_of(const Form& form, const photo_meta::PhotoMeta& meta) {
	if (const auto written = field(form, "eaten_at")) {
		if (const auto at = js::parse_date(*written)) return { *at, "manual" };
	}
	if (meta.taken_at_ms) return { *meta.taken_at_ms, "exif" };
	return { portus::now_ms(), "post" };
}

}

Reply add_with_photo(const MealDeps& deps, const RequestContext& ctx) {
	const bool is_enabled = deps.database.with([](db::Database& db) { return is_on(db, "meals_enabled"); });
	if (!is_enabled) return http::error_reply("meals are disabled", 403);
	Reply refusal;
	const std::optional<Form> form = read_form(ctx, refusal);
	if (!form) return refusal;

	const photo_meta::PhotoMeta meta = photo_meta::read_photo_meta(form->photo_bytes);
	const EatenAt eaten_at = eaten_at_of(*form, meta);
	const std::string_view extension = photo_extension(portus::utf8_decode_lossy(form->photo.filename), form->photo.content_type);
	double id = 0;
	std::string saved_name;
	std::string write_error;
	bool wants_analysis = false;
	Json meal;
	try {
		deps.database.with([&](db::Database& db) {
			//番号がファイルの名前に入るので、行を先に作る。書けなければ行も残さない
			lapilli::sqlite::Transaction transaction(db);
			wants_analysis = is_on(db, "meals_auto_vision");
			const std::int64_t row = insert(db, {
				.photo_path = "placeholder" + std::string(extension),
				.eaten_at = js::iso_string(static_cast<double>(eaten_at.at_ms)), .eaten_at_source = eaten_at.source,
				.location = locate(db, point_of(number_field(*form, "lat"), number_field(*form, "lon")), point_of(meta.lat, meta.lon), eaten_at.at_ms),
				.description = std::nullopt, .calories = std::nullopt, .ai_status = wants_analysis ? "pending" : "done", .user_note = field(*form, "user_note"),
			});
			id = static_cast<double>(row);
			try {
				saved_name = deps.photos.save(row, extension, form->photo_bytes);
			} catch (const std::runtime_error& error) {
				write_error = error.what();
				return;
			}
			update(db, id, Json::object({ { "photo_path", saved_name } }));
			meal = find(db, id);
			transaction.commit();
		});
	} catch (...) {
		deps.photos.remove(saved_name);		//行を残せなかった
		throw;
	}
	if (!write_error.empty()) return http::error_reply("write photo: " + write_error, 500);
	if (wants_analysis) enqueue_photo_analysis(deps, id);
	return meal_reply(meal, 201);
}

}
