// Domain: plugin-framework
#pragma once
//窓に出してよい番地は、自分の本体の画面だけ。それ以外の行き先は、既定のブラウザに渡すか、捨てる
#include <string>
#include <string_view>

namespace memoria::desktop {

inline constexpr int kDefaultPort = 5180;

//MEMORIA_PORT。番号として読めなければ、Electron 版と同じく既定に戻す
[[nodiscard]] int port_from_text(std::string_view text);

class OwnAddress {
public:
	explicit OwnAddress(int port);

	[[nodiscard]] int port() const { return port_; }
	//location.origin と同じ形 (http の 80 番は、番号を書かない)
	[[nodiscard]] const std::string& origin() const { return origin_; }
	[[nodiscard]] std::string page(std::string_view path) const { return origin_ + std::string(path); }
	//url は WebView2 が整えたもの (小文字の scheme と host、IDN は変換済み)
	[[nodiscard]] bool owns(std::string_view url) const;

private:
	int port_;
	std::string origin_;
};

enum class Destination {
	stay,		//窓の中で開く
	browser,	//既定のブラウザ
	nowhere,	//http でも https でもない (file: や、ほかのアプリを起こす番地)。開かない
};

//窓そのものの移動
[[nodiscard]] Destination destination_of(const OwnAddress& own, std::string_view url);
//新しい窓 (target=_blank、window.open)。自分の画面でも、窓は増やさずにブラウザで開く
[[nodiscard]] Destination new_window_destination(std::string_view url);

}
