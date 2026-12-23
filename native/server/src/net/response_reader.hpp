#pragma once
//HTTP/1.1 の応答を、上限を守って読む
#include <cstddef>
#include <functional>
#include <string>

#include <portus/http_message.hpp>

namespace memoria::server::net {

class ResponseReader {
public:
	//届いた分を buffer へ入れて長さを返す。相手が閉じたら 0
	using Source = std::function<std::size_t(char* buffer, std::size_t size)>;

	explicit ResponseReader(Source source) : source_(std::move(source)) {}

	//状態行と見出し。100 番台は読み飛ばす
	[[nodiscard]] portus::ResponseHead read_head();
	//本文。max_bytes を超えたら FetchError
	[[nodiscard]] std::string read_body(const portus::ResponseHead& head, std::size_t max_bytes);

private:
	[[nodiscard]] bool fill();
	void take(std::size_t count, std::string& out);
	[[nodiscard]] std::string take_line();
	[[nodiscard]] std::string read_chunks(std::size_t max_bytes);
	[[nodiscard]] std::string read_until_closed(std::size_t max_bytes);

	Source source_;
	std::string buffered_;
	std::size_t used_ = 0;
};

}
