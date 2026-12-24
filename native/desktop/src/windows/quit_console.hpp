// Domain: plugin-framework
#pragma once
#include <windows.h>

namespace memoria::desktop {

//CREATE_NEW_PROCESS_GROUP で起こしたコンソールのプログラムへ Ctrl+Break を送る (本体はこれを受けて、書き終えてから止まる)。送れたら true
[[nodiscard]] bool send_ctrl_break(DWORD process_id);

}
