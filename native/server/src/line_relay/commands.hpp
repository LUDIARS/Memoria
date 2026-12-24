// Domain: line-integration
#pragma once
//LINE の発言を、頼みごととして読む
#include <string>
#include <string_view>

namespace memoria::server::line_relay {

enum class CommandType {
	link,			//「つなぐ 123456」。argument は半角の 6 桁
	today_tasks,	//「きょうのタスク」
	task,			//「タスク ○○」。argument は 1 行に直した ○○。空のこともある
	diary,			//「にっき ○○」。同上
	unknown,
};

struct Command {
	CommandType type = CommandType::unknown;
	std::string argument;
};

[[nodiscard]] Command parse_command(std::string_view text);

}
