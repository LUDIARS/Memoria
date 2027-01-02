# シーンごとの IN/OUT

<!-- node ui/tools/build.mjs が作る。手で直さない -->

シーンが、どの操作に何を渡し、答えのどの欄を使うか。宣言と操作の形から作る。同じ名前の `.json` は機械が読む物、`.md` は人が読む物で、中身は同じ。

| シーン | 題 | 読む | 行う | まだ口が無い物 |
|---|---|---|---|---|
| [`advice`](advice.md) | AI のアドバイス | 1 | 1 |  |
| [`app-detail`](app-detail.md) | アプリ | 1 | 2 |  |
| [`apps`](apps.md) | アプリの辞書 | 1 | 0 |  |
| [`article`](article.md) | AI が書いた記事を読む | 1 | 1 |  |
| [`articles`](articles.md) | AI が書いた記事 | 2 | 0 |  |
| [`book-finds`](book-finds.md) | 新刊と薦める本 | 2 | 4 |  |
| [`book-new`](book-new.md) | 本を登録する | 0 | 3 |  |
| [`book-settings`](book-settings.md) | 本の設定 | 2 | 3 |  |
| [`bookmark`](bookmark.md) | ブックマーク 1 つ | 3 | 5 |  |
| [`bookmarks`](bookmarks.md) | ブックマーク | 2 | 1 |  |
| [`books`](books.md) | 本棚 | 2 | 2 |  |
| [`cards`](cards.md) | クレジットカード | 3 | 0 | 1 |
| [`clever-search`](clever-search.md) | 記録の全体から探す | 1 | 1 |  |
| [`diary`](diary.md) | 日記 | 3 | 0 | 1 |
| [`diary-ai-notes`](diary-ai-notes.md) | AI 記事をさかのぼって作る | 1 | 2 | 1 |
| [`diary-day`](diary-day.md) | 1 日の日記 | 4 | 5 |  |
| [`diary-day-health`](diary-day-health.md) | 1 日の体と移動 | 2 | 0 | 1 |
| [`diary-day-records`](diary-day-records.md) | 1 日の記録 | 5 | 0 |  |
| [`diary-week`](diary-week.md) | 1 週間の週報 | 2 | 2 |  |
| [`dictionary`](dictionary.md) | 辞書 | 2 | 2 |  |
| [`dictionary-entry`](dictionary-entry.md) | 単語 | 2 | 3 | 1 |
| [`dig`](dig.md) | 調べた結果 | 4 | 4 |  |
| [`dig-cloud`](dig-cloud.md) | ワードクラウド | 3 | 6 |  |
| [`digs`](digs.md) | 深く調べる | 3 | 2 |  |
| [`domain`](domain.md) | サイト | 2 | 3 |  |
| [`domains`](domains.md) | サイトの辞書 | 1 | 2 |  |
| [`endpoints`](endpoints.md) | 知っている宛先 | 2 | 1 |  |
| [`furusato`](furusato.md) | ふるさと納税 | 3 | 2 |  |
| [`furusato-advice`](furusato-advice.md) | ふるさと納税の AI の提案 | 1 | 1 |  |
| [`furusato-gift-new`](furusato-gift-new.md) | 返礼品を記録する | 0 | 1 |  |
| [`furusato-income`](furusato-income.md) | 年収と控除 | 1 | 1 |  |
| [`furusato-wishes`](furusato-wishes.md) | 気になる返礼品 | 1 | 3 |  |
| [`goal-roadmap`](goal-roadmap.md) | 事業ロードマップの進み | 1 | 0 |  |
| [`goals`](goals.md) | 目標 | 3 | 0 |  |
| [`hub-ai`](hub-ai.md) | AI | 0 | 0 |  |
| [`hub-database`](hub-database.md) | データベース | 0 | 0 |  |
| [`hub-life`](hub-life.md) | くらし | 0 | 0 |  |
| [`hub-news`](hub-news.md) | ニュース | 0 | 0 |  |
| [`hub-settings`](hub-settings.md) | 設定 | 0 | 0 |  |
| [`hub-worklog`](hub-worklog.md) | ログ | 1 | 0 | 1 |
| [`llm`](llm.md) | AI の使用量 | 2 | 1 |  |
| [`llm-period`](llm-period.md) | 期間ごとの AI の使用量 | 1 | 0 |  |
| [`log-apps`](log-apps.md) | アプリの時間 | 3 | 0 | 2 |
| [`log-browsing`](log-browsing.md) | 見たページ | 2 | 1 | 1 |
| [`log-commits`](log-commits.md) | GitHub | 2 | 0 | 1 |
| [`log-digs`](log-digs.md) | ディグ | 2 | 0 | 1 |
| [`log-errors`](log-errors.md) | エラー | 1 | 0 |  |
| [`log-games`](log-games.md) | ゲーム | 4 | 2 | 1 |
| [`log-prompts`](log-prompts.md) | AI への指示 | 2 | 0 | 1 |
| [`log-research`](log-research.md) | Gemini で調べた事 | 2 | 1 | 2 |
| [`log-servers`](log-servers.md) | サーバの稼働 | 3 | 0 | 1 |
| [`meal`](meal.md) | 食事 1 件 | 2 | 6 | 1 |
| [`meal-new`](meal-new.md) | 写真なしで食事を登録する | 0 | 1 |  |
| [`meals`](meals.md) | 食事 | 2 | 0 |  |
| [`meals-day`](meals-day.md) | 日付で食事を探す | 1 | 0 | 1 |
| [`news-digest`](news-digest.md) | 今日のニュースのまとめ | 1 | 2 |  |
| [`news-discover`](news-discover.md) | おすすめの順の記事 | 2 | 5 | 1 |
| [`news-feeds`](news-feeds.md) | フィード | 2 | 6 |  |
| [`news-interests`](news-interests.md) | 興味のテーマ | 1 | 5 |  |
| [`news-latest`](news-latest.md) | 新しい順の記事 | 1 | 5 |  |
| [`news-settings`](news-settings.md) | ニュースの設定 | 1 | 3 |  |
| [`news-starred`](news-starred.md) | スターを付けた記事 | 1 | 5 |  |
| [`note`](note.md) | 記事 | 2 | 0 |  |
| [`notes`](notes.md) | ノート | 2 | 0 |  |
| [`packet-process`](packet-process.md) | プロセス 1 つの通信 | 1 | 1 |  |
| [`packet-processes`](packet-processes.md) | プロセスごとの通信 | 1 | 0 |  |
| [`packet-target`](packet-target.md) | 通信の相手 | 1 | 4 |  |
| [`packets`](packets.md) | 通信の記録 | 1 | 0 |  |
| [`project`](project.md) | リポジトリ | 3 | 2 |  |
| [`projects`](projects.md) | プロジェクト | 1 | 3 |  |
| [`queue`](queue.md) | 裏で進む作業 | 1 | 0 |  |
| [`receipts`](receipts.md) | レシート | 3 | 0 | 1 |
| [`recommend`](recommend.md) | おすすめ | 1 | 3 |  |
| [`release-settings`](release-settings.md) | 見張るサイトの設定 | 1 | 2 | 2 |
| [`release-source`](release-source.md) | 見張るサイトを直す | 1 | 2 | 2 |
| [`releases`](releases.md) | ソフトの新しい版 | 1 | 1 |  |
| [`search-report`](search-report.md) | 探した報告 | 1 | 0 |  |
| [`seeds`](seeds.md) | 記事のネタ | 1 | 2 |  |
| [`settings-ai`](settings-ai.md) | AI の使い方 | 2 | 2 |  |
| [`settings-api`](settings-api.md) | 外のサービスとのつなぎ | 6 | 8 |  |
| [`settings-discord`](settings-discord.md) | Discord | 1 | 1 |  |
| [`settings-doc`](settings-doc.md) | 手引き 1 つ | 1 | 0 |  |
| [`settings-home`](settings-home.md) | 帰宅と出発、LINE | 3 | 6 |  |
| [`settings-models`](settings-models.md) | 仕事ごとの AI とモデル | 1 | 1 | 1 |
| [`settings-notices`](settings-notices.md) | 通知 | 1 | 2 |  |
| [`settings-privacy`](settings-privacy.md) | 記録と表示 | 1 | 1 |  |
| [`settings-profile`](settings-profile.md) | プロフィール | 2 | 3 |  |
| [`settings-rule`](settings-rule.md) | 帰宅と出発の知らせ 1 つ | 2 | 2 | 3 |
| [`settings-rule-new`](settings-rule-new.md) | 帰宅と出発の知らせを足す | 1 | 1 | 1 |
| [`settings-setup`](settings-setup.md) | 手引き | 1 | 1 |  |
| [`shopping`](shopping.md) | お買い物 | 1 | 2 |  |
| [`shopping-shop`](shopping-shop.md) | 見に行く店 1 つ | 1 | 2 | 2 |
| [`shopping-shop-new`](shopping-shop-new.md) | 見に行く店を足す | 0 | 1 | 1 |
| [`shopping-shops`](shopping-shops.md) | 見に行く店 | 1 | 1 |  |
| [`spending`](spending.md) | 消費傾向 | 2 | 3 |  |
| [`task`](task.md) | タスクを直す | 2 | 3 | 1 |
| [`task-new`](task-new.md) | タスクを足す | 1 | 1 |  |
| [`tasks`](tasks.md) | タスク | 3 | 3 | 1 |
| [`tasks-done`](tasks-done.md) | 済んだタスク | 2 | 1 |  |
| [`throughput`](throughput.md) | 開発量 | 1 | 1 |  |
| [`track-settings`](track-settings.md) | 位置の受け取り方 | 3 | 0 |  |
| [`tracks`](tracks.md) | 軌跡 | 7 | 0 | 1 |
| [`transit-ride-new`](transit-ride-new.md) | 乗車を記録する | 0 | 1 |  |
| [`transit-rides`](transit-rides.md) | 乗車の記録 | 1 | 2 |  |
| [`transit-search`](transit-search.md) | 経路を調べる | 1 | 1 |  |
| [`trend-topics`](trend-topics.md) | 世の中のトレンド | 1 | 0 |  |
| [`trends`](trends.md) | 傾向 | 10 | 0 |  |
| [`tutorial`](tutorial.md) | はじめての Memoria | 5 | 3 |  |
| [`weather`](weather.md) | 天気 | 3 | 4 | 1 |
| [`weather-settings`](weather-settings.md) | 天気の設定 | 2 | 1 |  |
| [`word`](word.md) | 語 | 0 | 3 |  |
| [`workplace`](workplace.md) | 作業場所を直す | 2 | 2 |  |
| [`workplace-new`](workplace-new.md) | 作業場所を足す | 1 | 1 |  |
| [`workplaces`](workplaces.md) | 作業場所 | 2 | 1 |  |
