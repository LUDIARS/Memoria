// Domain: personality-export
#include "personality/features.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <string_view>
#include <unordered_set>
#include <utility>

#include <portus/text.hpp>

namespace memoria::server::personality {

using portus::Json;

namespace {

constexpr std::size_t kMinTasks = 5;
constexpr std::size_t kMinActivities = 20;
constexpr std::size_t kMinDiaries = 5;
constexpr std::size_t kHoursPerDay = 24;

struct Axis {
	const char* id;
	const char* label;
	const char* negative;
	const char* positive;
};

//score は -1 (negative 寄り) から 1 (positive 寄り) まで。4 桁に丸める
Json axis_json(const Axis& axis, double score, std::size_t sample_size) {
	constexpr double kScale = 10'000;
	return Json::object({
		{ "id", axis.id }, { "label", axis.label }, { "poles", Json::array({ axis.negative, axis.positive }) },
		{ "score", std::floor(std::clamp(score, -1.0, 1.0) * kScale + 0.5) / kScale }, { "sampleSize", sample_size },
	});
}

double ratio_of(std::ptrdiff_t part, std::size_t whole) {
	return static_cast<double>(part) / static_cast<double>(whole);
}

std::vector<std::string> categories_of(const std::string& written) {
	std::vector<std::string> out;
	for (std::size_t start = 0; start <= written.size();) {
		const std::size_t end = std::min(written.find(',', start), written.size());
		const std::string_view one = portus::ecma_trim(std::string_view(written).substr(start, end - start));
		if (!one.empty()) out.emplace_back(one);
		start = end + 1;
	}
	return out;
}

//期日を決めて進めるか、その場で動くか
std::optional<Json> structuring(const Inputs& inputs) {
	if (inputs.tasks.size() < kMinTasks) return std::nullopt;
	const double ratio = ratio_of(std::ranges::count_if(inputs.tasks, &TaskInput::has_due_date), inputs.tasks.size());
	return axis_json({ "structuring", "Structuring", "即応型", "計画型" }, 2 * ratio - 1, inputs.tasks.size());
}

//同じ分類に留まるか、頻繁に切り替えるか
std::optional<Json> focus(const Inputs& inputs) {
	std::size_t categorized = 0;
	std::size_t written = 0;
	std::unordered_set<std::string> unique;
	for (const TaskInput& task : inputs.tasks) {
		std::vector<std::string> categories = categories_of(task.category);
		if (!categories.empty()) ++categorized;
		written += categories.size();
		unique.insert(std::make_move_iterator(categories.begin()), std::make_move_iterator(categories.end()));
	}
	if (categorized < kMinTasks) return std::nullopt;
	return axis_json({ "focus", "Focus", "探索型", "持続型" }, 1 - 2 * ratio_of(static_cast<std::ptrdiff_t>(unique.size()), written), categorized);
}

//時間帯のばらつき。0 (いつも同じ時) から 1 (どの時も同じだけ)
double hour_spread(const std::vector<int>& hours) {
	std::array<double, kHoursPerDay> counts{};
	for (const int hour : hours) counts.at(static_cast<std::size_t>(hour)) += 1;
	const double total = static_cast<double>(hours.size());
	if (hours.empty()) return 0;
	double entropy = 0;
	for (const double count : counts) {
		if (count > 0) entropy -= count / total * std::log2(count / total);
	}
	return entropy / std::log2(static_cast<double>(kHoursPerDay));
}

//作業時間のばらつき (変動係数)。1.5 を 1 とみなす
double minutes_spread(const std::vector<double>& minutes) {
	constexpr double kWidest = 1.5;
	const auto count = static_cast<double>(minutes.size());
	const double mean = std::accumulate(minutes.begin(), minutes.end(), 0.0) / count;
	const double variance = std::accumulate(minutes.begin(), minutes.end(), 0.0, [mean](double sum, double one) { return sum + (one - mean) * (one - mean); }) / count;
	return std::clamp(std::sqrt(variance) / mean / kWidest, 0.0, 1.0);
}

//決まった時間帯に同じだけ働くか、日によって変わるか
std::optional<Json> rhythm(const Inputs& inputs) {
	std::vector<double> minutes;
	std::ranges::copy_if(inputs.work_minutes, std::back_inserter(minutes), [](double one) { return one > 0; });
	std::vector<double> spreads;
	if (inputs.activity_kinds.size() >= kMinActivities) spreads.push_back(hour_spread(inputs.activity_hours));
	if (minutes.size() >= kMinDiaries) spreads.push_back(minutes_spread(minutes));
	if (spreads.empty()) return std::nullopt;
	const double spread = std::accumulate(spreads.begin(), spreads.end(), 0.0) / static_cast<double>(spreads.size());
	return axis_json({ "rhythm", "Rhythm", "規則型", "変動型" }, 2 * spread - 1, inputs.activity_kinds.size() + inputs.work_minutes.size());
}

//始めたことをやり切るか
std::optional<Json> completion(const Inputs& inputs) {
	if (inputs.tasks.size() < kMinTasks) return std::nullopt;
	const double ratio = ratio_of(std::ranges::count_if(inputs.tasks, &TaskInput::is_done), inputs.tasks.size());
	return axis_json({ "completion", "Completion", "着手型", "完遂型" }, 2 * ratio - 1, inputs.tasks.size());
}

//Discord での活動の割合。Discord を繋いでいなければ軸を出さない
std::optional<Json> social(const Inputs& inputs) {
	constexpr std::string_view kDiscordKinds[] = { "discord_message", "discord_presence", "discord_voice", "discord_reaction" };
	if (inputs.activity_kinds.size() < kMinActivities) return std::nullopt;
	const std::ptrdiff_t count = std::ranges::count_if(inputs.activity_kinds, [&](const std::string& kind) { return std::ranges::find(kDiscordKinds, kind) != std::ranges::end(kDiscordKinds); });
	if (count == 0) return std::nullopt;
	return axis_json({ "social", "Social", "単独型", "協調型" }, 2 * ratio_of(count, inputs.activity_kinds.size()) - 1, inputs.activity_kinds.size());
}

}

Json personality_axes(const Inputs& inputs) {
	Json axes = Json::array();
	for (const auto axis : { structuring, focus, rhythm, completion, social }) {
		if (std::optional<Json> found = axis(inputs)) axes.push_back(std::move(*found));
	}
	return axes;
}

}
