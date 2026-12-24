// Domain: web-frontend
#pragma once
//設定 > 通知: この端末で WebPush を受ける登録・試し送り・登録した端末
#include "ui/screens.hpp"

namespace memoria::server::ui {

//この端末を登録するボタン。Page::scripts に "notices.js" が要る。はじめての案内でも使う
[[nodiscard]] Html subscribe_form(const Visit& visit);

void add_notice_settings_screens(Screens& screens);

}
