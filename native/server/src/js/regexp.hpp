// Domain: native-foundation
#pragma once
//利用者が設定に書いた正規表現 (new RegExp(source))。std::regex は使わない (日本語や長い文で壊れるため)
//  フラグの無い ECMAScript の形と、ブラウザが昔から許している緩い書き方 (Annex B) を、V8 と同じに読む
#include <memory>
#include <string_view>

namespace memoria::server::js {

namespace regexp {
struct Program;
}

class RegExp {
public:
	//書き方が違えば std::invalid_argument (文は V8 と同じ)
	explicit RegExp(std::string_view source);

	//pattern.test(text)。text は妥当な UTF-8。手間が掛かりすぎる組み合わせは std::runtime_error (Node 版は応答が返らなくなる)
	[[nodiscard]] bool test(std::string_view text) const;

private:
	std::shared_ptr<const regexp::Program> program_;
};

}
