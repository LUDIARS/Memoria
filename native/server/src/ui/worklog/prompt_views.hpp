// Domain: web-frontend
#pragma once
//その日のコミットと、AI への指示 (/api/activity/events)。Gemini には、ブラウザで調べた答えの控えも出す
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::worklog_screen {

[[nodiscard]] portus::Reply show_commits(Visit& visit);
[[nodiscard]] portus::Reply show_claude(Visit& visit);
[[nodiscard]] portus::Reply show_codex(Visit& visit);
[[nodiscard]] portus::Reply show_gemini(Visit& visit);
//Gemini の Web 版で調べた答えを貼って残す
[[nodiscard]] portus::Reply keep_research(Visit& visit);

}
