// Domain: plugin-framework
#pragma once
//ログインしたときに起こすコマンド (HKCU\...\Run に書く文)
#include <filesystem>
#include <string>
#include <string_view>

namespace memoria::desktop {

//"C:\…\memoria-desktop.exe" --hidden
[[nodiscard]] std::wstring login_command(const std::filesystem::path& program);
//いまの実行ファイルを起こす文か。前に別の場所へ置いた版の登録は、自分のものとみなさない
[[nodiscard]] bool starts_this_program(std::wstring_view command, const std::filesystem::path& program);

}
