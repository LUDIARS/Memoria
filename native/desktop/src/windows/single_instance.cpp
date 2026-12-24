// Domain: plugin-framework
#include "single_instance.hpp"

#include "main_window.hpp"

namespace memoria::desktop {

namespace {

constexpr const wchar_t* kMutexName = L"Local\\com.ludiars.memoria.desktop";
constexpr int kLooks = 30;
constexpr DWORD kLookEveryMs = 100;

}

SingleInstance::SingleInstance() {
	SetLastError(ERROR_SUCCESS);
	mutex_ = UniqueHandle(CreateMutexW(nullptr, FALSE, kMutexName));
	//別の権限で動いているものがいるときは、開けずに ERROR_ACCESS_DENIED になる
	is_first_ = mutex_ && GetLastError() != ERROR_ALREADY_EXISTS;
}

void SingleInstance::show_first() {
	for (int look = 0; look < kLooks; ++look) {
		if (const HWND window = FindWindowW(kMainWindowClass, nullptr)) {
			DWORD process_id = 0;
			GetWindowThreadProcessId(window, &process_id);
			AllowSetForegroundWindow(process_id);		//利用者が今起こした側にしか、前へ出す権利が無い
			PostMessageW(window, kShowWindowMessage, 0, 0);
			return;
		}
		Sleep(kLookEveryMs);
	}
}

}
