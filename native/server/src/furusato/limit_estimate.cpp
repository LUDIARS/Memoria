// Domain: furusato-gifts
#include "furusato/limit_estimate.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include <lapilli/js_math.hpp>

namespace memoria::server::furusato {

using lapilli::js_math::js_round;
using portus::Json;

namespace {

constexpr double kNoLimit = std::numeric_limits<double>::infinity();
constexpr const char* kNote = "この金額は概算です。医療費控除・住宅ローン控除・iDeCo等の個別事情や実際の社会保険料率により変動します。正確な金額は自治体の早見表・税理士・確定申告書等でご確認ください。";

//給与所得控除: max_income までは income * rate + base
struct IncomeBracket {
	double max_income;
	double rate;
	double base;
};
constexpr IncomeBracket kIncomeBrackets[] = {
	{ 1'625'000, 0, 550'000 }, { 1'800'000, 0.4, -100'000 }, { 3'600'000, 0.3, 80'000 }, { 6'600'000, 0.2, 440'000 }, { 8'500'000, 0.1, 1'100'000 }, { kNoLimit, 0, 1'950'000 },
};

struct TaxBracket {
	double max_taxable;
	double rate;
};
constexpr TaxBracket kTaxBrackets[] = {
	{ 1'950'000, 0.05 }, { 3'300'000, 0.10 }, { 6'950'000, 0.20 }, { 9'000'000, 0.23 }, { 18'000'000, 0.33 }, { 40'000'000, 0.40 }, { kNoLimit, 0.45 },
};

//所得税と住民税で額の違う控除
struct Deductions {
	double basic;
	double spouse;
	double general_dependent;
	double specific_dependent;		//19〜22 歳
};
constexpr Deductions kIncomeTax{ 480'000, 380'000, 380'000, 630'000 };
constexpr Deductions kResidentTax{ 430'000, 330'000, 330'000, 450'000 };

double employment_income(double income) {
	const auto* bracket = std::ranges::find_if(kIncomeBrackets, [&](const IncomeBracket& each) { return income <= each.max_income; });
	return std::max(income - js_round(income * bracket->rate + bracket->base), 0.0);
}

double taxable_income(const Json& settings, const Deductions& deductions) {
	const double income = settings.at("annual_income_yen").as_number();
	double total = deductions.basic + settings.at("other_deductions_yen").as_number();
	if (settings.at("marital_status") == Json("spouse_deduction")) total += deductions.spouse;
	total += settings.at("dependents_general").as_number() * deductions.general_dependent;
	total += settings.at("dependents_specific").as_number() * deductions.specific_dependent;
	return std::max(employment_income(income) - js_round(income * settings.at("social_insurance_rate").as_number()) - total, 0.0);
}

}

Json estimate_limit(const Json& settings) {
	constexpr double kResidentTaxRate = 0.10;
	constexpr double kSpecialShare = 0.2;			//住民税の特例の分は、所得割の 2 割まで
	constexpr double kReconstructionTax = 1.021;
	constexpr double kOwnBurdenYen = 2'000;
	const double taxable = taxable_income(settings, kIncomeTax);
	const auto* bracket = std::ranges::find_if(kTaxBrackets, [&](const TaxBracket& each) { return taxable <= each.max_taxable; });
	const double rate_percent = bracket->rate * 100;
	const double resident_tax = js_round(taxable_income(settings, kResidentTax) * kResidentTaxRate);
	//税率は 45% までなので、割る数は 0.9 - 0.46 より小さくならない
	const double limit = std::floor((resident_tax * kSpecialShare) / (0.9 - (rate_percent / 100) * kReconstructionTax) + kOwnBurdenYen);
	return Json::object({
		{ "limitYen", limit }, { "employmentIncomeYen", employment_income(settings.at("annual_income_yen").as_number()) },
		{ "incomeTaxRatePercent", rate_percent }, { "residentTaxIncomeLevyYen", resident_tax }, { "note", kNote },
	});
}

}
