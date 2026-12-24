// Domain: plugin-framework
#pragma once
//窓の中の画面 (WebView2)。自分の本体の番地だけを出し、画面からの依頼も、その番地からのものだけを渡す
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <windows.h>

#include "page_address.hpp"
#include "window_notice.hpp"

namespace memoria::desktop {

//どれも窓のスレッドで、WebView2 の呼び戻しの中から呼ぶ。待つことや、この WebPage を消すことはしない (後に回す)
struct WebPageEvents {
	std::function<void()> on_loaded;							//画面が出た (本体の「見つかりません」の画面も含む)
	std::function<void()> on_unreachable;						//本体につながらなかった
	std::function<void(NoticeKind, std::string)> on_failed;		//WebView2 が起きない・落ちた。作り直すこと
	std::function<void(std::string)> on_message;				//画面から届いた JSON
	std::function<void(std::string)> on_outside;				//既定のブラウザで開く番地
	std::function<void(std::wstring)> on_title;
};

struct WebPageOptions {
	std::filesystem::path data_folder;		//Cookie や localStorage の置き場
	std::string script;						//画面を読み込む前に差し込む JS
	std::string first_url;
	bool has_devtools = false;
};

class WebPage {
public:
	//すぐに戻る。用意ができしだい first_url を開き、結果は events で知らせる
	WebPage(HWND parent, OwnAddress own, WebPageOptions options, WebPageEvents events);
	~WebPage();
	WebPage(const WebPage&) = delete;
	WebPage& operator=(const WebPage&) = delete;

	//最後に開こうとした画面を、もう一度開く
	void retry();
	//自分の本体の画面が出ているときだけ届く
	void send(const std::string& json);
	//確かめ用。戻り値は受け取らない
	void run_script(const std::string& script);

	void fill(const RECT& inside);		//窓の大きさか場所が変わった
	void set_visible(bool visible);
	void focus();

private:
	struct State;
	std::shared_ptr<State> state_;
};

}
