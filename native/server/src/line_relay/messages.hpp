// Domain: line-integration
#pragma once
//LINE の返事の形 (server/line-relay/messages.ts)。確認は 2 つのボタンで、押すと "mm:yes:<番号>" か "mm:no:<番号>" が届く
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::line_relay {

[[nodiscard]] portus::Json text_message(const std::string& text);
[[nodiscard]] portus::Json confirm_message(const std::string& question, const std::string& pending_id);

struct ConfirmAnswer {
	bool is_yes = false;
	std::string pending_id;
};
//知らない形なら nullopt
[[nodiscard]] std::optional<ConfirmAnswer> parse_answer(std::string_view data);

}
