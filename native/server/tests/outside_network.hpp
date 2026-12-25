// Domain: native-foundation
#pragma once
//テスト用: 外の相手の代わりに、この端末の port へつなぐ
#include <string>
#include <vector>

#include "net/public_hop.hpp"

namespace memoria::server::testing_support {

//名前を引けば、公開のアドレスになる。private. で始まる名前だけは、公開でないアドレスになって断られる
inline net::PublicNetwork network_to(int port) {
	return {
		.lookup = [](const std::string& host) { return std::vector{ *net::parse_ip_address(host.starts_with("private.") ? "127.0.0.1" : "198.51.100.7") }; },
		.connect = [port](const net::IpAddress&, int, const net::Patience& patience) { return net::connect_to(*net::parse_ip_address("127.0.0.1"), port, patience); },
	};
}

}
