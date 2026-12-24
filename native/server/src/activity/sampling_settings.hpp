// Domain: activity-tracking
#pragma once
//アプリと Steam の控えを取る間隔などの設定
#include <chrono>
#include <optional>

#include <portus/json.hpp>

#include "settings/store.hpp"

namespace memoria::server::activity {

//画面に返す形。Steam の鍵は、入っているかどうかだけを返す
[[nodiscard]] portus::Json sampling_view(const settings::Values& values);

//画面から来た変更のうち、受け付けるものだけ
[[nodiscard]] settings::Patch sampling_patch(const portus::Json& body);

//控えを取る間隔。切ってあれば nullopt
struct SamplingPlan {
	std::optional<std::chrono::seconds> app;
	std::optional<std::chrono::minutes> steam;
};
[[nodiscard]] SamplingPlan sampling_plan(const settings::Values& values);

//画面から「いま取る」を押したときに、1 行が表す秒数。設定が数でなければ NaN
[[nodiscard]] double manual_sample_seconds(const settings::Values& values);

}
