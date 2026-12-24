// Domain: furusato-gifts
#pragma once
//控除の上限のおおよその計算。総務省の早見表と同じ考え方で、医療費控除や住宅ローン控除などは見ない (だから note を必ず返す)
#include <portus/json.hpp>

namespace memoria::server::furusato {

//settings は profile の行。{ limitYen, employmentIncomeYen, incomeTaxRatePercent, residentTaxIncomeLevyYen, note }
[[nodiscard]] portus::Json estimate_limit(const portus::Json& settings);

}
