// Domain: plugin-framework
#pragma once
#include <string>

namespace memoria::desktop {

//既定のブラウザで開く。url は、new_window_destination が browser と答えたものだけを渡すこと。失敗は WindowsError
void open_in_browser(const std::string& url);

}
