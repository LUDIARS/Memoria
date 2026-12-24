// Domain: environment-sensing
#include "weather/codes.hpp"

#include "js/coerce.hpp"

namespace memoria::server::weather {

bool is_rain_code(double code) {
	return (code >= 51 && code <= 67) || (code >= 80 && code <= 82) || (code >= 95 && code <= 99);
}

Description describe_code(double code) {
	const auto is_between = [code](double first, double last) { return code >= first && code <= last; };
	if (code == 0) return { "☀️", "快晴" };
	if (code == 1) return { "🌤", "おおむね晴れ" };
	if (code == 2) return { "⛅", "一部曇り" };
	if (code == 3) return { "☁️", "曇り" };
	if (code == 45 || code == 48) return { "🌫", "霧" };
	if (is_between(51, 57)) return { "🌦", "霧雨" };
	if (is_between(61, 67)) return { "🌧", "雨" };
	if (is_between(71, 77) || code == 85 || code == 86) return { "🌨", "雪" };
	if (is_between(80, 82)) return { "🌧", "にわか雨" };
	if (is_between(95, 99)) return { "⛈", "雷雨" };
	return { "🌡", "code " + js::to_string(code) };
}

Description describe_code(const portus::Json* code) {
	if (code && code->is_number()) return describe_code(code->as_number());
	return { "🌡", "code " + (code ? js::to_string(*code) : "undefined") };
}

}
