// Domain: environment-sensing
#include "weather/provider.hpp"

#include <stdexcept>

#include <portus/util.hpp>

#include "net/known_service.hpp"

namespace memoria::server::weather {

namespace {

constexpr int kTimeoutMs = 9'000;		//画面とほかのサービスは 10 秒で諦めるので、それより先に答える

struct Address {
	const char* env_name;
	const char* official;
};

Address address_of(Provider provider) {
	switch (provider) {
	case Provider::open_meteo: return { "MEMORIA_OPEN_METEO_BASE", "https://api.open-meteo.com" };
	case Provider::metno: return { "MEMORIA_METNO_BASE", "https://api.met.no" };
	case Provider::openweathermap: return { "MEMORIA_OPENWEATHERMAP_BASE", "https://api.openweathermap.org" };
	case Provider::weatherapi: return { "MEMORIA_WEATHERAPI_BASE", "https://api.weatherapi.com" };
	}
	throw std::logic_error("unknown weather provider");
}

//application/x-www-form-urlencoded の決まり。encodeURIComponent と違うのは、空白と ! ~ ' ( )
std::string form_component(std::string_view text) {
	std::string out;
	const std::string encoded = portus::percent_encode_component(text);
	for (std::size_t at = 0; at < encoded.size(); ++at) {
		switch (encoded[at]) {
		case '!': out += "%21"; break;
		case '~': out += "%7E"; break;
		case '\'': out += "%27"; break;
		case '(': out += "%28"; break;
		case ')': out += "%29"; break;
		case '%':
			if (encoded.compare(at, 3, "%20") == 0) {
				out += '+';
				at += 2;
				break;
			}
			[[fallthrough]];
		default: out += encoded[at];
		}
	}
	return out;
}

}

std::string provider_base(Provider provider, const EnvLookup& env) {
	const Address address = address_of(provider);
	return net::service_base(env, address.env_name, address.official);
}

std::string form_encoded(const std::vector<std::pair<std::string_view, std::string>>& fields) {
	std::string out;
	for (const auto& [name, value] : fields) {
		if (!out.empty()) out += '&';
		out += form_component(name);
		out += '=';
		out += form_component(value);
	}
	return out;
}

portus::Json ask_provider(const std::string& name, const std::string& url, const portus::HeaderList& headers, const runtime::StopFlag& stop) {
	const portus::FetchResponse response = net::call_service({ .url = url, .headers = headers, .body = {}, .timeout_ms = kTimeoutMs }, stop);
	if (!response.ok()) throw std::runtime_error(name + ": " + std::to_string(response.status) + " " + portus::status_text(response.status));
	return net::service_json(response);
}

}
