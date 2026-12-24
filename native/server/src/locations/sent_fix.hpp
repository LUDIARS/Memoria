// Domain: location-and-presence
#pragma once
//端末 (OwnTracks の HTTP モードなど) が送ってきた本文を読む
#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include <portus/json.hpp>

#include "locations/fix.hpp"

namespace memoria::server::locations {

//項目の名前は、Memoria のもの (accuracy_m) と OwnTracks の短いもの (acc) のどちらでもよい。
//端末の名前が本文に無ければ header_device を使う。読めなければ、相手に返す理由の文
[[nodiscard]] std::variant<Fix, std::string> read_sent_fix(const portus::Json& body, const std::optional<std::string>& header_device, std::int64_t now_ms);

}
