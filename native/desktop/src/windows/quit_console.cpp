// Domain: plugin-framework
#include "quit_console.hpp"

namespace memoria::desktop {

bool send_ctrl_break(DWORD process_id) {
	//合図は同じコンソールの中にしか送れない。窓のプログラムは自分のコンソールを持たないので、相手のもの (見えない) に少しだけつなぐ
	if (!AttachConsole(process_id)) return false;
	const bool is_sent = GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, process_id) != 0;
	FreeConsole();
	return is_sent;
}

}
