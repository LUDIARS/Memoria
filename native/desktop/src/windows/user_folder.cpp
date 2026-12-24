// Domain: plugin-framework
#include "user_folder.hpp"

#include <windows.h>
//windows.h の後に置く
#include <objbase.h>
#include <shlobj.h>

#include "windows_error.hpp"

namespace memoria::desktop {

std::filesystem::path user_folder() {
	PWSTR found = nullptr;
	const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &found);
	const std::filesystem::path base = SUCCEEDED(result) ? std::filesystem::path(found) : std::filesystem::path();
	CoTaskMemFree(found);
	if (FAILED(result)) throw WindowsError("利用者のフォルダが分かりません", static_cast<DWORD>(result));
	const std::filesystem::path folder = base / "MemoriaDesktop";
	std::filesystem::create_directories(folder);
	return folder;
}

}
