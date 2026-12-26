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
#include <portus/crypto.hpp>
#include <portus/http_multipart.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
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

constexpr const char* kTooLarge = "Payload Too Large";

struct Form {
	portus::MultipartForm parts;
	std::string_view photo_bytes;
	portus::MultipartFile photo;
};

std::string content_type_of(const RequestContext& ctx) {
	return ctx.headers.combined("content-type").value_or("");
}

bool is_url_encoded(std::string_view content_type) {
	const std::string_view type = content_type.substr(0, content_type.find(';'));
	return portus::to_lower(portus::ecma_trim(type)) == "application/x-www-form-urlencoded";
}

chains::Refusal too_large(const std::string& message) {
	return { 413, "MEMORIA_PAYLOAD_TOO_LARGE", message };
}

portus::MultipartResult parse_form(const RequestContext& ctx) {
	lorica::input_budget budget(lorica::budget_limits{ 2 * kMaxUploadBytes, kFormLimits.max_parts, 8 * kFormLimits.max_parts, 0 });
	return portus::parse_multipart_form_data(content_type_of(ctx), ctx.body, kFormLimits, budget);
}

Form read_form(const RequestContext& ctx) {
	portus::MultipartResult read = parse_form(ctx);
	switch (read.status) {
	case MultipartStatus::ok: break;
	case MultipartStatus::not_multipart:
	case MultipartStatus::invalid_boundary:
	case MultipartStatus::malformed:
		//ふつうのフォームは読めるが、写真は入らない
		throw chains::invalid_argument(is_url_encoded(content_type_of(ctx)) ? "photo (File) required" : "multipart/form-data required");
	default: throw too_large(kTooLarge);
	}
	const auto photo = read.form.files.find("photo");
	if (photo == read.form.files.end()) throw chains::invalid_argument("photo (File) required");
	if (photo->second.length == 0) throw chains::invalid_argument("empty photo");
	if (photo->second.length > kMaxPhotoBytes) throw too_large("photo too large (max " + std::to_string(kMaxPhotoBytes) + " bytes)");
	const portus::MultipartFile file = photo->second;
	return { std::move(read.form), std::string_view(ctx.body).substr(file.offset, file.length), file };
}

//String(form.get(name) ?? '').trim()。空なら nullopt
std::optional<std::string> field(const portus::MultipartForm& form, const std::string& name) {
	if (form.files.contains(name)) return "[object File]";
	const auto found = form.fields.find(name);
	return found == form.fields.end() ? std::nullopt : non_empty(portus::utf8_decode_lossy(found->second));
}

std::optional<double> number_field(const portus::MultipartForm& form, const std::string& name) {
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

EatenAt eaten_at_of(const portus::MultipartForm& form, const photo_meta::PhotoMeta& meta) {
	if (const auto written = field(form, "eaten_at")) {
		if (const auto at = js::parse_date(*written)) return { *at, "manual" };
	}
	if (meta.taken_at_ms) return { *meta.taken_at_ms, "exif" };
	return { portus::now_ms(), "post" };
}

}

PhotoEntry read_photo_entry(const RequestContext& ctx) {
	const Form form = read_form(ctx);
	const photo_meta::PhotoMeta meta = photo_meta::read_photo_meta(form.photo_bytes);
	const EatenAt eaten_at = eaten_at_of(form.parts, meta);
	return {
		.photo = std::string(form.photo_bytes),
		.extension = std::string(photo_extension(portus::utf8_decode_lossy(form.photo.filename), form.photo.content_type)),
		.eaten_at_ms = eaten_at.at_ms, .eaten_at_source = eaten_at.source,
		.written_place = point_of(number_field(form.parts, "lat"), number_field(form.parts, "lon")), .photo_place = point_of(meta.lat, meta.lon),
		.user_note = field(form.parts, "user_note"),
	};
}

Written add_with_photo(const MealDeps& deps, const PhotoEntry& entry) {
	std::string saved_name;
	std::string write_error;
	Written out;
	try {
		deps.database.with([&](db::Database& db) {
			//番号がファイルの名前に入るので、行を先に作る。書けなければ行も残さない
			lapilli::sqlite::Transaction transaction(db);
			const bool wants_analysis = is_on(db, "meals_auto_vision");
			const std::int64_t row = insert(db, {
				.photo_path = "placeholder" + entry.extension,
				.eaten_at = js::iso_string(static_cast<double>(entry.eaten_at_ms)), .eaten_at_source = entry.eaten_at_source,
				.location = locate(db, entry.written_place, entry.photo_place, entry.eaten_at_ms),
				.description = std::nullopt, .calories = std::nullopt, .ai_status = wants_analysis ? "pending" : "done", .user_note = entry.user_note,
			});
			const auto id = static_cast<double>(row);
			try {
				saved_name = deps.photos.save(row, entry.extension, entry.photo);
			} catch (const std::runtime_error& error) {
				write_error = error.what();
				return;
			}
			update(db, id, Json::object({ { "photo_path", saved_name } }));
			out = { find(db, id), wants_analysis ? Question::photo(id) : Question::none(id) };
			transaction.commit();
		});
	} catch (...) {
		deps.photos.remove(saved_name);		//行を残せなかった
		throw;
	}
	if (!write_error.empty()) throw chains::Refusal(500, "MEMORIA_STORAGE_FAILED", "write photo: " + write_error);
	return out;
}

Reply receive_photo(const MealDeps& deps, const RequestContext& ctx) {
	try {
		deps.database.with(require_enabled);
		const Written written = add_with_photo(deps, read_photo_entry(ctx));
		enqueue(deps, written.next);
		return meal_reply(written.meal, 201);
	} catch (const chains::Refusal& refusal) {
		return std::string_view(refusal.what()) == kTooLarge ? http::payload_too_large_reply() : http::error_reply(refusal.what(), refusal.status());
	}
}

std::optional<std::string> chain_start_of_form(const RequestContext& ctx) {
	if (ctx.body.find("name=\"ctx\"") == std::string::npos) return std::nullopt;		//ふつうの要求で、フォームを二度読まない
	const portus::MultipartResult read = parse_form(ctx);
	if (read.status != MultipartStatus::ok) return std::nullopt;
	const auto context = read.form.fields.find("ctx");
	if (context == read.form.fields.end()) return std::nullopt;
	Json params = Json::object();
	for (const char* name : { "eaten_at", "lat", "lon", "user_note" }) {
		if (const auto text = field(read.form, name)) params.set(name, *text);
	}
	const auto photo = read.form.files.find("photo");
	const std::string_view bytes = photo == read.form.files.end() ? std::string_view() : std::string_view(ctx.body).substr(photo->second.offset, photo->second.length);
	params.set("photo_sha256", portus::hex(portus::sha256(bytes)));
	return "{\"ctx\":" + context->second + "," + params.dump().substr(1);
}

}
