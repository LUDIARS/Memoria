// Domain: spending-log
#include "spending_log/contract.hpp"

#include <stdexcept>
#include <utility>

#include "js/shape_check.hpp"

namespace memoria::server::spending_log {

using js::NumberRule;
using js::ShapeChecker;
using js::Spot;
using portus::Json;

namespace {

constexpr int kSchemaVersion = 1;
constexpr js::TextLength kCurrencyLength{ .min = 3, .max = 8 };
constexpr const char* kUrlRefusal = "URL must use http or https";

enum class Origin { quaestor, stored };

template <class Check>
Json nullable(const Spot& at, Check check) {
	return at.is_null() ? Json() : check(at);
}

class RecordReader {
public:
	RecordReader(ShapeChecker& check, Origin origin) : check_(check), origin_(origin) {}

	Json record(const Spot& at);
	Json daily_summary(const Spot& at);

	template <class Read>
	Json list(const Spot& at, Read read) {
		if (!check_.array(at)) return {};
		Json out = Json::array();
		for (std::size_t i = 0; i < at.value()->items().size(); ++i) out.push_back(read(at.item(i)));
		return out;
	}

private:
	Json text_or_null(const Spot& at) {
		return nullable(at, [&](const Spot& here) { return check_.text(here); });
	}
	Json number_or_null(const Spot& at, const NumberRule& rule) {
		return nullable(at, [&](const Spot& here) { return check_.number(here, rule); });
	}
	Json url_or_null(const Spot& at) {
		return nullable(at, [&](const Spot& here) { return check_.web_url(here, kUrlRefusal); });
	}
	Json category(const Spot& at) { return check_.choice(at, { "food", "clothing", "toy", "undetermined" }); }

	Json place(const Spot& at);
	Json location(const Spot& at);
	Json payment(const Spot& at);
	Json item(const Spot& at);
	Json expense(const Spot& at);
	Json source_refs(const Spot& at);

	ShapeChecker& check_;
	Origin origin_;
};

Json RecordReader::location(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("latitude", check_.number(at.key("latitude"), { .min = -90, .max = 90 }));
	out.set("longitude", check_.number(at.key("longitude"), { .min = -180, .max = 180 }));
	out.set("accuracy_m", number_or_null(at.key("accuracy_m"), { .min = 0 }));
	return out;
}

Json RecordReader::place(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("name", text_or_null(at.key("name")));
	out.set("google_place_id", text_or_null(at.key("google_place_id")));
	out.set("google_maps_url", url_or_null(at.key("google_maps_url")));
	out.set("location", nullable(at.key("location"), [&](const Spot& here) { return location(here); }));
	return out;
}

Json RecordReader::payment(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("kind", check_.choice(at.key("kind"), { "credit_card", "bank", "cash", "digital_wallet", "other", "undetermined" }));
	out.set("label", text_or_null(at.key("label")));
	return out;
}

Json RecordReader::item(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("name", check_.text(at.key("name"), { .min = 1 }));
	out.set("price", check_.number(at.key("price"), { .is_integer = true }));
	out.set("quantity", number_or_null(at.key("quantity"), { .above = 0 }));
	out.set("category", category(at.key("category")));
	return out;
}

Json RecordReader::expense(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("planned", nullable(at.key("planned"), [&](const Spot& here) { return check_.boolean(here); }));
	out.set("rate", number_or_null(at.key("rate"), { .min = 0, .max = 1 }));
	out.set("rule_id", number_or_null(at.key("rule_id"), { .is_integer = true, .above = 0 }));
	return out;
}

Json RecordReader::source_refs(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("transaction_id", text_or_null(at.key("transaction_id")));
	out.set("receipt_ids", list(at.key("receipt_ids"), [&](const Spot& here) { return check_.text(here); }));
	return out;
}

Json RecordReader::record(const Spot& at) {
	if (!check_.object(at)) return {};
	Json out = Json::object();
	out.set("id", check_.text(at.key("id"), { .min = 1 }));
	out.set("privacy_class", check_.literal(at.key("privacy_class"), kPrivacyClass));
	out.set("retention_scope", check_.literal(at.key("retention_scope"), kRetentionScope));
	const Spot scope = at.key("llm_relay_scope");
	out.set("llm_relay_scope", origin_ == Origin::quaestor ? check_.literal(scope, kDiaryOnly) : check_.choice(scope, { kDiaryOnly, kDiaryAndAdvice }));
	out.set("source_kind", check_.choice(at.key("source_kind"), { "transaction", "receipt" }));
	out.set("date", check_.date(at.key("date")));
	out.set("occurred_at", nullable(at.key("occurred_at"), [&](const Spot& here) { return check_.utc_time(here); }));
	out.set("amount", check_.number(at.key("amount"), { .is_integer = true, .above = 0 }));
	out.set("currency", check_.text(at.key("currency"), kCurrencyLength));
	out.set("place", place(at.key("place")));
	out.set("payment", payment(at.key("payment")));
	out.set("items", list(at.key("items"), [&](const Spot& here) { return item(here); }));
	out.set("purchase_category", category(at.key("purchase_category")));
	out.set("expense", expense(at.key("expense")));
	out.set("source_refs", source_refs(at.key("source_refs")));
	out.set("source_updated_at", check_.utc_time(at.key("source_updated_at")));
	return out;
}

//取り込みには使わないが、形が違えば全体を断るので確かめる
Json RecordReader::daily_summary(const Spot& at) {
	if (!check_.object(at)) return {};
	const NumberRule whole_amount{ .is_integer = true, .min = 0 };
	Json out = Json::object();
	out.set("date", check_.date(at.key("date")));
	out.set("currency", check_.text(at.key("currency"), kCurrencyLength));
	out.set("total_amount", check_.number(at.key("total_amount"), whole_amount));
	out.set("places", list(at.key("places"), [&](const Spot& here) -> Json {
		if (!check_.object(here)) return {};
		Json place = Json::object();
		place.set("name", text_or_null(here.key("name")));
		place.set("google_maps_url", url_or_null(here.key("google_maps_url")));
		place.set("amount", check_.number(here.key("amount"), whole_amount));
		return place;
	}));
	return out;
}

Json accepted(const ShapeChecker& check, Json value) {
	if (!check.passed()) throw std::runtime_error(check.message());
	return value;
}

}

Json check_export(const Json& written) {
	ShapeChecker check;
	RecordReader reader(check, Origin::quaestor);
	const Spot root(written);
	Json out = Json::object();
	if (check.object(root)) {
		out.set("schema_version", check.literal(root.key("schema_version"), kSchemaVersion));
		out.set("privacy_class", check.literal(root.key("privacy_class"), kPrivacyClass));
		out.set("retention_scope", check.literal(root.key("retention_scope"), kRetentionScope));
		out.set("llm_relay_scope", check.literal(root.key("llm_relay_scope"), kDiaryOnly));
		out.set("date_from", check.date(root.key("date_from")));
		out.set("date_to", check.date(root.key("date_to")));
		out.set("records", reader.list(root.key("records"), [&](const Spot& at) { return reader.record(at); }));
		out.set("daily_summaries", reader.list(root.key("daily_summaries"), [&](const Spot& at) { return reader.daily_summary(at); }));
	}
	return accepted(check, std::move(out));
}

Json check_stored_record(const Json& stored) {
	ShapeChecker check;
	Json record = RecordReader(check, Origin::stored).record(Spot(stored));
	return accepted(check, std::move(record));
}

}
