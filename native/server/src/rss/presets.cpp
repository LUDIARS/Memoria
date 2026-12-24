// Domain: feed-ingestion
#include "rss/presets.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

struct Preset {
	const char* label;
	const char* url;
	const char* kind;
	const char* category;
	const char* description;
};

constexpr Preset kPresets[] = {
	{ "Google トレンド (日本・急上昇)", "https://trends.google.co.jp/trending/rss?geo=JP", "google_trends", "トレンド", "日本でいま急激に検索されているワード (マクロトレンド)" },
	{ "Google トレンド (US)", "https://trends.google.com/trending/rss?geo=US", "google_trends", "トレンド", "米国の急上昇検索ワード" },
	{ "Google ニュース検索 (例: AI)", "https://news.google.com/rss/search?hl=ja&gl=JP&ceid=JP:ja&q=AI", "rss", "トレンド", "キーワード検索の RSS 化。 登録後に URL 末尾の q= を編集してテーマ変更可" },
	{ "はてブ 人気エントリー (総合)", "https://b.hatena.ne.jp/hotentry.rss", "hatena", "トレンド", "はてブで多くブックマークされた話題のページ" },
	{ "はてブ 新着 (総合)", "https://b.hatena.ne.jp/entrylist.rss", "hatena", "トレンド", "人気になる前の早耳ネタ" },
	{ "はてブ テクノロジー", "https://b.hatena.ne.jp/hotentry/it.rss", "hatena", "テック", "はてブ人気の IT/テクノロジーカテゴリ" },
	{ "Publickey", "https://www.publickey1.jp/atom.xml", "rss", "テック", "エンタープライズIT / クラウド / 開発" },
	{ "Zenn トレンド", "https://zenn.dev/feed", "rss", "テック", "日本語技術記事コミュニティ" },
	{ "Hacker News", "https://news.ycombinator.com/rss", "rss", "テック", "海外テックの定番。 HN フロントページ" },
	{ "Qiita 人気記事", "https://qiita.com/popular-items/feed", "rss", "テック", "日本語技術記事コミュニティ (人気)" },
	{ "ITmedia NEWS", "https://rss.itmedia.co.jp/rss/2.0/news_bursts.xml", "rss", "テック", "IT・ガジェット・速報" },
	{ "＠IT", "https://rss.itmedia.co.jp/rss/2.0/ait.xml", "rss", "テック", "エンジニア向け技術情報" },
	{ "企業テックブログまとめ", "https://yamadashy.github.io/tech-blog-rss-feed/feeds/rss.xml", "rss", "テック", "有志による企業テックブログ一括まとめ" },
	{ "GIGAZINE", "https://gigazine.net/news/rss_2.0/", "rss", "テック", "テック / サイエンス / カルチャー" },
	{ "はてブ 世の中 (ニュース)", "https://b.hatena.ne.jp/hotentry/social.rss", "hatena", "ニュース", "はてブ人気の社会・ニュースカテゴリ" },
	{ "はてブ 総合ホットエントリー", "https://b.hatena.ne.jp/hotentry/all.rss", "hatena", "ニュース", "はてブ全カテゴリの人気エントリー" },
	{ "Reddit r/technology", "https://www.reddit.com/r/technology/.rss", "rss", "ニュース", "海外 Reddit のテクノロジー板" },
	{ "はてブ 経済・政治", "https://b.hatena.ne.jp/hotentry/economics.rss", "hatena", "ビジネス", "はてブ人気の経済・政治・ビジネス" },
	{ "NHK ニュース 主要", "https://www.nhk.or.jp/rss/news/cat0.xml", "rss", "ニュース", "NHK の主要ニュース" },
	{ "TechCrunch", "https://techcrunch.com/feed/", "rss", "ビジネス", "スタートアップ / VC / 新製品 (英語)" },
};

}

Json presets() {
	Json list = Json::array();
	for (const Preset& preset : kPresets) {
		list.push_back(Json::object({
			{ "label", preset.label }, { "url", preset.url }, { "kind", preset.kind }, { "category", preset.category }, { "description", preset.description },
		}));
	}
	return list;
}

}
