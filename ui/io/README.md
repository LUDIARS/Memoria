# シーンごとの IN/OUT

<!-- node ui/tools/build.mjs が作る。手で直さない -->

シーンが、どの操作に何を渡し、答えのどの欄を使うか。宣言と操作の形から作る。同じ名前の `.json` は機械が読む物、`.md` は人が読む物で、中身は同じ。

| シーン | 題 | 読む | 行う | まだ口が無い物 |
|---|---|---|---|---|
| [`app-detail`](app-detail.md) | アプリ | 1 | 2 |  |
| [`apps`](apps.md) | アプリの辞書 | 1 | 0 |  |
| [`bookmark`](bookmark.md) | ブックマーク 1 つ | 3 | 5 |  |
| [`bookmarks`](bookmarks.md) | ブックマーク | 2 | 1 |  |
| [`cards`](cards.md) | クレジットカード | 3 | 0 | 1 |
| [`clever-search`](clever-search.md) | 記録の全体から探す | 1 | 1 |  |
| [`dictionary`](dictionary.md) | 辞書 | 2 | 2 |  |
| [`dictionary-entry`](dictionary-entry.md) | 単語 | 2 | 3 | 1 |
| [`domain`](domain.md) | サイト | 2 | 3 |  |
| [`domains`](domains.md) | サイトの辞書 | 1 | 2 |  |
| [`endpoints`](endpoints.md) | 知っている宛先 | 2 | 1 |  |
| [`hub-database`](hub-database.md) | データベース | 0 | 0 |  |
| [`hub-worklog`](hub-worklog.md) | ログ | 1 | 0 | 1 |
| [`log-apps`](log-apps.md) | アプリの時間 | 3 | 0 | 2 |
| [`log-browsing`](log-browsing.md) | 見たページ | 2 | 1 | 1 |
| [`log-commits`](log-commits.md) | GitHub | 2 | 0 | 1 |
| [`log-digs`](log-digs.md) | 調べもの | 2 | 0 | 1 |
| [`log-errors`](log-errors.md) | エラー | 1 | 0 |  |
| [`log-games`](log-games.md) | ゲーム | 4 | 2 | 1 |
| [`log-prompts`](log-prompts.md) | AI への指示 | 2 | 0 | 1 |
| [`log-research`](log-research.md) | Gemini で調べた事 | 2 | 1 | 2 |
| [`log-servers`](log-servers.md) | サーバの稼働 | 3 | 0 | 1 |
| [`note`](note.md) | 記事 | 2 | 0 |  |
| [`notes`](notes.md) | ノート | 2 | 0 |  |
| [`project`](project.md) | リポジトリ | 3 | 2 |  |
| [`projects`](projects.md) | プロジェクト | 1 | 3 |  |
| [`receipts`](receipts.md) | レシート | 3 | 0 | 1 |
| [`search-report`](search-report.md) | 探した報告 | 1 | 0 |  |
| [`spending`](spending.md) | 消費傾向 | 2 | 3 |  |
| [`task`](task.md) | タスクを直す | 2 | 3 | 1 |
| [`task-new`](task-new.md) | タスクを足す | 1 | 1 |  |
| [`tasks`](tasks.md) | タスク | 3 | 3 | 1 |
| [`tasks-done`](tasks-done.md) | 済んだタスク | 2 | 1 |  |
| [`throughput`](throughput.md) | 開発量 | 1 | 1 |  |
| [`track-settings`](track-settings.md) | 位置の受け取り方 | 3 | 0 |  |
| [`tracks`](tracks.md) | 軌跡 | 7 | 0 | 1 |
| [`trends`](trends.md) | 傾向 | 10 | 0 |  |
| [`weather`](weather.md) | 天気 | 3 | 4 | 1 |
| [`weather-settings`](weather-settings.md) | 天気の設定 | 2 | 1 |  |
| [`word`](word.md) | 語 | 0 | 3 |  |
| [`workplace`](workplace.md) | 作業場所を直す | 2 | 2 |  |
| [`workplace-new`](workplace-new.md) | 作業場所を足す | 1 | 1 |  |
| [`workplaces`](workplaces.md) | 作業場所 | 2 | 1 |  |
