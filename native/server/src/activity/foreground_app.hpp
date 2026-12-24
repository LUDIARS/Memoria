// Domain: activity-tracking
#pragma once
//いま最前面にあるアプリ (server/lib/app-activity-sampler.ts)
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "runtime/stop.hpp"

namespace memoria::server::activity {

struct ForegroundApp {
	std::string process_name;
	std::optional<std::string> window_title;
};

//前面の窓が無い・読めないときは nullopt。停止は runtime::Stopped
using ForegroundReader = std::function<std::optional<ForegroundApp>()>;

//この OS の読み方。Windows は Win32 を直接、macOS は osascript、Linux は xdotool (X11 だけ)
[[nodiscard]] ForegroundReader system_foreground_reader(runtime::StopFlag stop);

//コマンドを動かして標準出力を返す。動かせない・0 以外で終わるなら nullopt
using RunCommand = std::function<std::optional<std::string>(const std::vector<std::string>& argv)>;

[[nodiscard]] std::optional<ForegroundApp> foreground_from_xdotool(const RunCommand& run);
[[nodiscard]] std::optional<ForegroundApp> foreground_from_osascript(const RunCommand& run);

}
