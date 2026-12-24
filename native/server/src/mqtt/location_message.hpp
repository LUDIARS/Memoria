// Domain: location-and-presence
#pragma once
//MQTT で届いた OwnTracks の位置を読む。読み方は memoria-owntracks と同じ (native/owntracks/message)
#include <optional>
#include <string>
#include <string_view>

#include "locations/fix.hpp"

namespace memoria::server::mqtt {

//topic が filter に当たるか。"+" は 1 段、"#" は残り全部
[[nodiscard]] bool matches_topic(std::string_view topic, std::string_view filter);

//"owntracks/<人>/<端末>" に届いた位置。位置でなければ nullopt。時刻が日付の範囲を超えていれば std::out_of_range
[[nodiscard]] std::optional<locations::Fix> read_location(std::string_view topic, std::string_view payload, const std::string& owner);

}
