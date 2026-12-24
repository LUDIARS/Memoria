// Domain: plugin-framework
#include "system_browser.hpp"

#include <windows.h>
//windows.h の後に置く
#include <shellapi.h>

#include "page_address.hpp"
#include "wide_text.hpp"
#include "windows_error.hpp"

namespace memoria::desktop {

void open_in_browser(const std::string& url) {
	//ShellExecute はファイルやほかのアプリも起こせるので、ここでも確かめる
	if (new_window_destination(url) != Destination::browser) return;
	const std::wstring target = wide(url);
	SHELLEXECUTEINFOW request{};
	request.cbSize = sizeof request;
	request.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
	request.lpVerb = L"open";
	request.lpFile = target.c_str();
	request.nShow = SW_SHOWNORMAL;
	if (!ShellExecuteExW(&request)) throw WindowsError("既定のブラウザを開けません", GetLastError());
}

}
