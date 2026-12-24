// Domain: spending-log
#include "spending_log/analytics.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <unordered_map>
#include <utility>

#include <lapilli/js_math.hpp>

#include "js/ascii_integer.hpp"
#include "js/date_parse.hpp"
#include "js/plain_order.hpp"

namespace memoria::server::spending_log {

using lapilli::js_math::js_round;
using portus::Json;

namespace {

using Records = std::vector<const Json*>;

constexpr std::size_t kMinRecurringMonths = 2;		//同じ店の同じ金額が、この数の月に出てくれば定期課金の候補
constexpr double kOutlierFactor = 3;				//分類の中央値の何倍から、突出した支出とみなすか
constexpr std::size_t kMinRecordsForMedian = 3;
constexpr std::size_t kMaxListed = 10;				//店と、突出した支出
constexpr std::size_t kMonthLength = 7;				//"2026-01"
constexpr double kMsPerDay = 86'400'000;
constexpr char kKeySeparator = '\0';				//店や支払いの名前に出てこない字
constexpr const char* kUnknownPlace = "(場所不明)";
constexpr std::array kWeekdays{ "日", "月", "火", "水", "木", "金", "土" };

using Labels = std::initializer_list<std::pair<const char*, const char*>>;

std::string label_in(Labels labels, const std::string& key) {
	const auto found = std::ranges::find(labels, key, &std::pair<const char*, const char*>::first);
	return found == labels.end() ? key : found->second;
}

std::string source_kind_label(const std::string& kind) {
	return label_in({ { "receipt", "レシート" }, { "transaction", "クレカ / 取引明細" } }, kind);
}

}

std::string category_label(const std::string& category) {
	return label_in({ { "food", "食費" }, { "clothing", "衣類" }, { "toy", "趣味 / 玩具" }, { "undetermined", "未分類" } }, category);
}

std::string payment_label(const Json& payment) {
	if (payment.at("label").is_string()) return payment.at("label").as_string();
	return label_in({ { "credit_card", "クレジットカード" }, { "bank", "銀行" }, { "cash", "現金" }, { "digital_wallet", "電子マネー / Pay" }, { "other", "その他" }, { "undetermined", "不明" } },
		payment.at("kind").as_string());
}

namespace {

double round2(double value) {
	return js_round(value * 100) / 100;
}

double amount_of(const Json& record) {
	return record.at("amount").as_number();
}

const Json& place_name(const Json& record) {
	return record.at("place").at("name");
}

std::string month_of(const Json& record) {
	return record.at("date").as_string().substr(0, kMonthLength);
}

double midnight_ms(const std::string& date) {
	return static_cast<double>(js::parse_date(date + "T00:00:00Z").value());
}

//0 = 日曜
std::size_t weekday_of(const std::string& date) {
	const std::chrono::sys_time<std::chrono::milliseconds> midnight{ std::chrono::milliseconds(static_cast<std::int64_t>(midnight_ms(date))) };
	return std::chrono::weekday(std::chrono::floor<std::chrono::days>(midnight)).c_encoding();
}

//見つけた順を保つ寄せ集め (JS の Map)
template <class T>
class Groups {
public:
	template <class Make>
	T& find_or_add(const std::string& key, Make make) {
		const auto [found, is_new] = index_.try_emplace(key, items_.size());
		if (is_new) items_.push_back(make());
		return items_[found->second];
	}
	std::vector<T>& items() { return items_; }

private:
	std::vector<T> items_;
	std::unordered_map<std::string, std::size_t> index_;
};

struct Bucket {
	std::string key;
	std::string label;
	double amount = 0;
	double count = 0;
};

using TextOf = std::function<std::string(const Json&)>;

//金額の大きい順。同じ金額なら見つけた順
Json buckets(const Records& records, double total, const TextOf& key_of, const TextOf& label_of, std::size_t max_listed = SIZE_MAX) {
	Groups<Bucket> groups;
	for (const Json* record : records) {
		const std::string key = key_of(*record);
		Bucket& bucket = groups.find_or_add(key, [&] { return Bucket{ .key = key, .label = label_of(*record) }; });
		bucket.amount += amount_of(*record);
		bucket.count += 1;
	}
	std::ranges::stable_sort(groups.items(), std::ranges::greater{}, &Bucket::amount);
	Json out = Json::array();
	for (const Bucket& bucket : groups.items()) {
		if (out.items().size() == max_listed) break;
		out.push_back(Json::object({ { "key", bucket.key }, { "label", bucket.label }, { "amount", bucket.amount }, { "count", bucket.count },
			{ "share", total > 0 ? round2(bucket.amount / total) : 0 } }));
	}
	return out;
}

struct Month {
	std::string month;
	double amount = 0;
	double count = 0;
};

Json month_view(const Month& month) {
	return Json::object({ { "month", month.month }, { "amount", month.amount }, { "count", month.count } });
}

//古い順
std::vector<Month> monthly_totals(const Records& records) {
	Groups<Month> groups;
	for (const Json* record : records) {
		const std::string name = month_of(*record);
		Month& month = groups.find_or_add(name, [&] { return Month{ .month = name }; });
		month.amount += amount_of(*record);
		month.count += 1;
	}
	std::ranges::sort(groups.items(), {}, &Month::month);
	return std::move(groups.items());
}

std::string previous_month(const std::string& month) {
	constexpr int kFirstPlainYear = 100;		//Date.UTC は 0〜99 年を 1900 年代と読む
	const std::string_view digits_of = month;		//YYYY-MM。日付は contract.cpp が受け取るときに確かめている
	int year = js::parse_ascii_integer<int>(digits_of.substr(0, 4)).value();
	int number = js::parse_ascii_integer<int>(digits_of.substr(5, 2)).value() - 1;
	if (year < kFirstPlainYear) year += 1900;
	if (number == 0) {
		--year;
		number = 12;
	}
	const std::string digits = std::to_string(year);
	return std::string(4 - std::min<std::size_t>(digits.size(), 4), '0') + digits + (number < 10 ? "-0" : "-") + std::to_string(number);
}

//いちばん新しい月と、その前の月。前の月の記録が無ければ null
Json month_over_month(const std::vector<Month>& months) {
	if (months.size() < 2) return {};
	const Month& latest = months.back();
	const auto previous = std::ranges::find(months, previous_month(latest.month), &Month::month);
	if (previous == months.end()) return {};
	const double delta = latest.amount - previous->amount;
	return Json::object({ { "latest", month_view(latest) }, { "previous", month_view(*previous) }, { "delta_amount", delta },
		{ "delta_ratio", previous->amount > 0 ? round2(delta / previous->amount) : 0 } });
}

struct Charge {
	Json place_name;
	double amount = 0;
	std::vector<std::string> months;
	Json payment_label;
};

Json recurring_charges(const Records& records) {
	Groups<Charge> groups;
	for (const Json* record : records) {
		const Json& name = place_name(*record);
		if (name.as_string().empty()) continue;
		const std::string key = name.as_string() + kKeySeparator + record->at("amount").dump();
		Charge& charge = groups.find_or_add(key, [&] { return Charge{ .place_name = name, .amount = amount_of(*record), .months = {}, .payment_label = record->at("payment").at("label") }; });
		if (std::string month = month_of(*record); std::ranges::find(charge.months, month) == charge.months.end()) charge.months.push_back(std::move(month));
	}
	std::vector<Charge>& charges = groups.items();
	std::erase_if(charges, [](const Charge& charge) { return charge.months.size() < kMinRecurringMonths; });
	std::ranges::stable_sort(charges, std::ranges::greater{}, [](const Charge& charge) { return static_cast<double>(charge.months.size()) * charge.amount; });
	Json out = Json::array();
	for (Charge& charge : charges) {
		std::ranges::sort(charge.months);
		Json months = Json::array();
		for (const std::string& month : charge.months) months.push_back(month);
		out.push_back(Json::object({ { "place_name", charge.place_name }, { "amount", charge.amount }, { "months", std::move(months) }, { "payment_label", charge.payment_label } }));
	}
	return out;
}

double median_amount(const Records& records) {
	std::vector<double> amounts;
	for (const Json* record : records) amounts.push_back(amount_of(*record));
	std::ranges::sort(amounts);
	const std::size_t middle = amounts.size() / 2;
	return amounts.size() % 2 == 0 ? js_round((amounts[middle - 1] + amounts[middle]) / 2) : amounts[middle];
}

//分類の中央値から大きく外れた支出
Json outliers(const Records& records) {
	Groups<Records> categories;
	for (const Json* record : records) categories.find_or_add(record->at("purchase_category").as_string(), [] { return Records(); }).push_back(record);
	struct Outlier {
		const Json* record;
		double median;
	};
	std::vector<Outlier> found;
	for (const Records& category : categories.items()) {
		if (category.size() < kMinRecordsForMedian) continue;
		const double median = median_amount(category);
		for (const Json* record : category) {
			if (amount_of(*record) >= median * kOutlierFactor) found.push_back({ record, median });
		}
	}
	std::ranges::stable_sort(found, std::ranges::greater{}, [](const Outlier& outlier) { return amount_of(*outlier.record); });
	if (found.size() > kMaxListed) found.resize(kMaxListed);
	Json out = Json::array();
	for (const auto& [record, median] : found) {
		out.push_back(Json::object({ { "id", record->at("id") }, { "date", record->at("date") }, { "place_name", place_name(*record) }, { "amount", amount_of(*record) },
			{ "purchase_category", record->at("purchase_category") }, { "median_of_category", median } }));
	}
	return out;
}

Json planned_breakdown(const Records& records) {
	double planned = 0;
	double unplanned = 0;
	double undetermined = 0;
	for (const Json* record : records) {
		const Json& is_planned = record->at("expense").at("planned");
		(is_planned.is_null() ? undetermined : is_planned.as_bool() ? planned : unplanned) += amount_of(*record);
	}
	return Json::object({ { "planned", planned }, { "unplanned", unplanned }, { "undetermined", undetermined } });
}

}

Json analyze(const Json& records, const std::string& currency, const DateRange& range) {
	Records target;
	double total = 0;
	for (const Json& record : records.items()) {
		if (record.at("currency").as_string() != currency) continue;
		target.push_back(&record);
		total += amount_of(record);
	}
	const double days = std::max(1.0, std::floor((midnight_ms(range.to) - midnight_ms(range.from)) / kMsPerDay) + 1);
	const std::vector<Month> months = monthly_totals(target);
	Json month_list = Json::array();
	for (const Month& month : months) month_list.push_back(month_view(month));
	const auto text = [](const char* name) { return [name](const Json& record) { return record.at(name).as_string(); }; };
	const auto place = [](const Json& record) { return place_name(record).is_string() ? place_name(record).as_string() : kUnknownPlace; };
	return Json::object({
		{ "currency", currency }, { "date_from", range.from }, { "date_to", range.to },
		{ "record_count", target.size() }, { "total_amount", total }, { "daily_average", js_round(total / days) },
		{ "by_source_kind", buckets(target, total, text("source_kind"), [](const Json& record) { return source_kind_label(record.at("source_kind").as_string()); }) },
		{ "by_purchase_category", buckets(target, total, text("purchase_category"), [](const Json& record) { return category_label(record.at("purchase_category").as_string()); }) },
		//種類も鍵に入れる。名前だけだと、別の種類の支払いが 1 つに混ざることがある
		{ "by_payment", buckets(target, total,
			[](const Json& record) { return record.at("payment").at("kind").as_string() + kKeySeparator + record.at("payment").at("label").as_string(); },
			[](const Json& record) { return payment_label(record.at("payment")); }) },
		{ "by_place", buckets(target, total, place, place, kMaxListed) },
		{ "by_weekday", buckets(target, total,
			[](const Json& record) { return std::to_string(weekday_of(record.at("date").as_string())); },
			[](const Json& record) { return std::string(kWeekdays[weekday_of(record.at("date").as_string())]); }) },
		{ "monthly_totals", std::move(month_list) }, { "month_over_month", month_over_month(months) },
		{ "recurring_charges", recurring_charges(target) }, { "outliers", outliers(target) }, { "planned_vs_unplanned", planned_breakdown(target) },
	});
}

std::vector<std::string> list_currencies(const Json& records) {
	struct Counted {
		std::string currency;
		std::size_t count = 0;
	};
	Groups<Counted> groups;
	for (const Json& record : records.items()) {
		const std::string& currency = record.at("currency").as_string();
		++groups.find_or_add(currency, [&] { return Counted{ .currency = currency }; }).count;
	}
	std::ranges::stable_sort(groups.items(), [](const Counted& a, const Counted& b) {
		return a.count != b.count ? a.count > b.count : js::compare_plain_text(a.currency, b.currency) < 0;
	});
	std::vector<std::string> out;
	for (const Counted& counted : groups.items()) out.push_back(counted.currency);
	return out;
}

}
