// Domain: plugin-framework
//窓に出してよい番地と、起動の決まり
#include <filesystem>
#include <string>

#include "launch_options.hpp"
#include "login_command.hpp"
#include "page_address.hpp"
#include "test.hpp"
#include "window_notice.hpp"

using namespace memoria::desktop;

TEST(desktop_port, "デスクトップ版: 番号として読めない MEMORIA_PORT は既定に戻す") {
	CHECK_EQ(port_from_text("5199"), 5199);
	for (const char* odd : { "", "0", "-1", "65536", "abc", "80x", " 80", "99999999999999999999" }) CHECK_EQ(port_from_text(odd), kDefaultPort);
}

TEST(desktop_own_address, "デスクトップ版: 窓に残るのは、自分の本体の番地だけ") {
	const OwnAddress own(5180);
	CHECK_STR(own.origin(), "http://localhost:5180");
	for (const char* inside : { "http://localhost:5180", "http://localhost:5180/", "http://localhost:5180/ui/diary?date=2026-12-24#x", "http://localhost:5180?share=1" }) {
		CHECK(destination_of(own, inside) == Destination::stay);
	}
	for (const char* outside : { "http://localhost:51800/", "http://localhost:5180@example.com/", "http://localhost:5180.example.com/", "https://localhost:5180/", "http://127.0.0.1:5180/",
			 "http://localhost/", "https://example.com/?u=http://localhost:5180/" }) {
		CHECK(destination_of(own, outside) == Destination::browser);
	}
	for (const char* refused : { "", "about:blank", "file:///C:/Windows/System32/calc.exe", "javascript:alert(1)", "data:text/html,x", "ms-settings:", "mailto:a@example.com", "http:/x", "\\\\server\\share" }) {
		CHECK(destination_of(own, refused) == Destination::nowhere);
	}
	CHECK_STR(OwnAddress(80).origin(), "http://localhost");
	CHECK(OwnAddress(80).owns("http://localhost/"));
	CHECK(!OwnAddress(80).owns("http://localhost:5180/"));
}

TEST(desktop_new_window, "デスクトップ版: 新しい窓は、自分の画面でも既定のブラウザへ。形の崩れた番地は渡さない") {
	CHECK(new_window_destination("http://localhost:5180/ui/diary") == Destination::browser);
	CHECK(new_window_destination("https://example.com/a?b=c&d=%22") == Destination::browser);
	CHECK(new_window_destination("https://example.com/ --flag") == Destination::nowhere);
	CHECK(new_window_destination("https://example.com/\"x") == Destination::nowhere);
	CHECK(new_window_destination("https://example.com/\n") == Destination::nowhere);
	CHECK(new_window_destination("https://example.com/" + std::string(9000, 'a')) == Destination::nowhere);
}

TEST(desktop_options, "デスクトップ版: 引数") {
	const LaunchOptions none = read_launch_options({ "--unknown", "hidden" });
	CHECK(!none.is_hidden && !none.has_devtools && !none.is_smoke);
	const LaunchOptions all = read_launch_options({ "--hidden", "--devtools", "--smoke" });
	CHECK(all.is_hidden && all.has_devtools && all.is_smoke);
}

TEST(desktop_login_command, "デスクトップ版: 自動起動の登録は、いまの実行ファイルのものだけを自分のものとみなす") {
	const std::filesystem::path program(L"C:/Apps/Memoria/memoria-desktop.exe");
	CHECK(login_command(program) == L"\"C:/Apps/Memoria/memoria-desktop.exe\" --hidden");
	CHECK(starts_this_program(login_command(program), program));
	CHECK(starts_this_program(L"\"c:/apps/memoria/MEMORIA-DESKTOP.exe\"", program));
	CHECK(!starts_this_program(L"\"C:/Old/memoria-desktop.exe\" --hidden", program));
	CHECK(!starts_this_program(L"", program));
}

TEST(desktop_notice, "デスクトップ版: 画面を出せないときの文に、理由とブラウザで開く番地が入る") {
	const OwnAddress own(5199);
	CHECK(notice_text(NoticeKind::server_missing, own, "理由").ends_with("\n\n理由"));
	CHECK(notice_text(NoticeKind::no_webview, own, "").find("http://localhost:5199/") != std::string::npos);
	CHECK_STR(notice_text(NoticeKind::connecting, own, ""), "Memoria を開いています…");
}
