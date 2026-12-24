// Domain: plugin-framework
#pragma once
//Memoria の本体 (HTTP) への要求。宛先は MEMORIA_URL で、同じ端末か、利用者が決めた相手だけ
#include <string>

#include <portus/json.hpp>

namespace memoria::mcp {

class MemoriaClient {
public:
	//base の終わりの / は落とす
	explicit MemoriaClient(std::string base);

	[[nodiscard]] const std::string& base() const { return base_; }

	//2xx でなければ std::runtime_error ("Memoria 404: <本文の頭>")。通信の失敗と時間切れも std::exception
	[[nodiscard]] portus::Json get(const std::string& path) const;
	[[nodiscard]] portus::Json post(const std::string& path, const portus::Json& body) const;
	[[nodiscard]] std::string get_text(const std::string& path) const;

private:
	std::string base_;
};

//MEMORIA_URL。無ければ http://localhost:5180
[[nodiscard]] std::string memoria_url();

}
