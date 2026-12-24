// Domain: plugin-framework
#pragma once
//ログインしたときの自動起動 (HKCU\Software\Microsoft\Windows\CurrentVersion\Run)。利用者の権限だけで動く
#include <filesystem>

namespace memoria::desktop {

//登録があり、タスク マネージャーで切られていないか
[[nodiscard]] bool starts_at_login(const std::filesystem::path& program);
//失敗は WindowsError
void set_starts_at_login(const std::filesystem::path& program, bool enabled);

}
