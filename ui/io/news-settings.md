# ニュースの設定 (`news-settings`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

取りに行く間隔、AI の使い方、通知と投稿を決めます。

開く所: `#news-settings`

必須パーツ:

- `news-settings`: どのくらいの頻度で取り、AI をどこまで使うかを決めます。

## 読む

### `news-settings.show`

ニュースの取得、採点、要約、通知の設定。段は `read`。使うパーツ: `news-settings`

今の口: `GET /api/rss/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `auto_score` | 真偽 | 必ず |
| `auto_summarize` | 真偽 | 必ず |
| `enabled` | 真偽 | 必ず |
| `min_score_notify` | 数 | 必ず |
| `notify_enabled` | 真偽 | 必ず |
| `poll_interval_minutes` | 数 | 必ず |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `news.refresh-all`

全部のフィードを今すぐ取りに行く。段は `write`。使うパーツ: `news-refresh`

今の口: `POST /api/rss/refresh`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `feeds` | 整数 | 必ず |
| `newArticles` | 整数 | 必ず |
| `scored` | 整数 | 必ず |
| `skipped` | 真偽 | 無い時がある |

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

ほかの取得が動いている時は、断らずに skipped が真で返る。

### `news-settings.save`

ニュースの設定を保存する。段は `write`。使うパーツ: `news-settings`

今の口: `PATCH /api/rss/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | 入力欄「決まった間隔で取りに行く」 |
| `auto_score` | 真偽 | 必須 | 入力欄「新しい記事を AI が自動で採点する」 |
| `auto_summarize` | 真偽 | 必須 | 入力欄「点の高い新しい記事を AI が自動で要約する」 |
| `notify_enabled` | 真偽 | 必須 | 入力欄「点の高い記事を通知する」 |
| `poll_interval_minutes` | 数 | 任意 | 入力欄「取りに行く間隔 (分)」 |
| `min_score_notify` | 数 | 任意 | 入力欄「通知する点」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `body required`: 送った中身を読めませんでした。画面を開き直してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

間隔は 5 分より短くできない。点は 0 から 1 に収める。どちらも断らずに直して保存する。

### `news.post-to-discord`

今日のダイジェストを Discord に投稿する。段は `human`。行う前に確かめる。使うパーツ: `news-discord`

今の口: `POST /api/rss/discord-post`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `Discord に投稿できませんでした (Bot 未接続?)`: Discord に投稿できませんでした。Discord の Bot がつながっているかを確かめてください。
- `not_ready`: Discord の Bot がつながっていません。設定の「Discord」を確かめてください。
- `news disabled`: ニュースの投稿を切ってあります。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

今日のダイジェストが無ければ、先に作る。trendingPosted はいつも偽。

## 移る先

`#hub-news`
