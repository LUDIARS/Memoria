// Domain: http-api
#pragma once
#include <cstdint>
#include <optional>

namespace memoria::server::health {

//このプロセスが実際に使っているメモリ (RSS / Working Set) のバイト数。調べられなければ nullopt
[[nodiscard]] std::optional<std::uint64_t> resident_memory_bytes();

}
