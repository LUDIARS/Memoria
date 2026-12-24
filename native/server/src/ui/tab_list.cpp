// Domain: web-frontend
#include "ui/tab_list.hpp"

#include <algorithm>
#include <array>

namespace memoria::server::ui {

namespace {

constexpr std::array kDatabase = std::to_array<SubTab>({
	{ "bookmarks", "📚 ブックマーク" }, { "dict", "📖 辞書" }, { "domain", "🏷 ドメイン" }, { "workplace", "🗺️ 作業場所" },
	{ "apps", "💻 アプリ" }, { "endpoints", "🛡 既知エンドポイント" }, { "weather", "🌤 天気" }, { "projects", "📦 プロジェクト" },
});

constexpr std::array kWorklog = std::to_array<SubTab>({
	{ "errors", "⚠ エラー" }, { "schedule", "📋 予定" }, { "github", "🐙 GitHub" }, { "claude", "🤖 Claude Code" }, { "gemini", "💎 Gemini" },
	{ "codex", "📜 Codex" }, { "browsing", "🌐 ブラウジング" }, { "dig", "🔎 ディグ" }, { "tracks", "🗺 軌跡" }, { "activity", "💻 アプリ" },
	{ "games", "🎮 ゲーム" }, { "receipt", "🧾 レシート" }, { "card", "💳 クレカ" }, { "spending", "💰 消費傾向" }, { "throughput", "📊 開発量" },
});

constexpr std::array kAi = std::to_array<SubTab>({
	{ "recommend", "✨ おすすめ" }, { "articles", "📰 AI記事" }, { "seeds", "📝 記事ネタ" }, { "advice", "💡 AIアドバイス" },
	{ "releases", "🔄 更新クローラー" }, { "trends", "📈 トレンド" },
});

constexpr std::array kTransit = std::to_array<SubTab>({ { "search", "🔎 検索" }, { "rides", "📋 乗車履歴" } });

constexpr std::array kSettings = std::to_array<SubTab>({
	{ "ai", "🤖 AI / モデル" }, { "api", "🔌 連携 / API key" }, { "profile", "🧍 プロフィール" }, { "privacy", "🔒 プライバシー / 表示" },
	{ "notices", "📱 通知" }, { "discord", "🤖 Discord" }, { "home", "🏠 帰宅・出発 / LINE" }, { "setup", "📚 セットアップ手順" },
});

constexpr std::array kUserApps = std::to_array<SubTab>({ { "packets", "🛡 通信の記録" }, { "furusato", "🎁 ふるさと納税" } });

constexpr std::array kTabs = std::to_array<Tab>({
	{ .id = "tasks", .label = "📝 タスク", .short_label = "📝 タスク" },
	{ .id = "notes", .label = "📓 ノート", .short_label = "📓 ノート" },
	{ .id = "database", .label = "🗄 データベース", .short_label = "🗄 DB", .subs = kDatabase },
	{ .id = "worklog", .label = "📝 ログ", .short_label = "📝 ログ", .subs = kWorklog },
	{ .id = "clever-search", .label = "🔭 クレバーサーチ", .short_label = "🔭 検索" },
	{ .id = "trends", .label = "📊 傾向", .short_label = "📊 傾向" },
	{ .id = "ai", .label = "🤖 AI", .short_label = "🤖 AI", .subs = kAi },
	{ .id = "llm", .label = "🧠 LLM", .short_label = "🧠 LLM" },
	{ .id = "dig", .label = "🔎 ディグる", .short_label = "🔎 ディグ" },
	{ .id = "diary", .label = "📅 日記", .short_label = "📅 日記" },
	{ .id = "meals", .label = "🍽 食事", .short_label = "🍽 食事" },
	{ .id = "transit", .label = "🚆 交通", .short_label = "🚆 交通", .subs = kTransit },
	{ .id = "queue", .label = "⚙ キュー", .short_label = "⚙ キュー" },
	{ .id = "rss", .label = "📰 ニュース", .short_label = "📰 ニュース" },
	{ .id = "shopping", .label = "🛒 お買い物検索くん", .short_label = "🛒 買い物" },
	{ .id = "books", .label = "📚 本", .short_label = "📚 本" },
	{ .id = "goals", .label = "🎯 今月の目標", .short_label = "🎯 目標" },
	{ .id = "userapps", .label = "🧩 ユーザーアプリ", .short_label = "🧩 アプリ", .subs = kUserApps },
	{ .id = "settings", .label = "⚙ 設定", .short_label = "⚙ 設定", .subs = kSettings, .is_in_bar = false },
});

}

std::span<const Tab> tabs() {
	return kTabs;
}

const Tab* find_tab(std::string_view id) {
	const auto found = std::ranges::find(kTabs, id, &Tab::id);
	return found == kTabs.end() ? nullptr : &*found;
}

std::string home_of(const Tab& tab) {
	return "/ui/" + std::string(tab.id) + (tab.subs.empty() ? "" : "/" + std::string(tab.subs.front().id));
}

}
