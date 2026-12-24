// Domain: plugin-framework
#pragma once
//フックが見たことを、活動の記録 (POST /api/activity/event) へ送る
#include <string>

#include <portus/json.hpp>

namespace memoria::mcp::hooks {

//1 秒で諦める。フックの元の仕事 (依頼の送信や commit) を妨げないよう、失敗しても例外は投げず、理由を返す (成功なら空)
[[nodiscard]] std::string post_activity(const std::string& base, const portus::Json& event);

}
