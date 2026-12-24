// Domain: native-foundation
#pragma once
//HTML の文字列からタグとコメントを順に見つける。node-html-parser の正規表現 (kMarkupPattern) と同じものをタグとみなす
#include <cstddef>
#include <optional>
#include <string_view>

namespace memoria::server::html {

struct Markup {
	std::size_t start = 0;
	std::size_t end = 0;				//">" の次
	bool comment = false;
	bool closing = false;				//"</name>"
	bool self_closing = false;			//"/>" で終わる
	std::string_view name;				//書かれたまま (大文字小文字を変えない)
	std::string_view attributes;		//名前の次から ">" (または "/>") の前まで
};

class MarkupScanner {
public:
	explicit MarkupScanner(std::string_view text) : text_(text) {}

	//次のタグかコメント。読んだ所の次から続ける
	[[nodiscard]] std::optional<Markup> next();
	void seek(std::size_t position) { position_ = position; }

private:
	std::string_view text_;
	std::size_t position_ = 0;
	bool comment_may_close_ = true;		//閉じていないコメントが並んでいても、終わりを探すのは 1 度だけにする
};

}
