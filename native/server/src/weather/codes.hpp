#pragma once
//天気の番号 (WMO) の読み方 (server/lib/weather.ts の describeCode)
#include <string>

namespace memoria::server::weather {

struct Description {
	std::string icon;
	std::string label;
};

[[nodiscard]] Description describe_code(double code);

}
