# 今日のニュースのまとめ (`news-digest`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

最近の上位の記事を、AI がまとめた文です。

開く所: `#news-digest`

必須パーツ:

- `news-digest`: 今日、何が話題かを短い文で知ります。

## 読む

### `news.digest`

いちばん新しいダイジェスト。段は `read`。使うパーツ: `news-digest`

今の口: `GET /api/rss/digest`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `digest` | 組 (空あり) | 必ず |
| `digest.content` | 文字 | 無い時がある |
| `digest.date` | 文字 | 無い時がある |

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

content は Markdown。article_ids は JSON の文字。今日の物とは限らない。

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

### `news.digest-make`

最近の上位の記事から、今日のダイジェストを AI に書かせる。段は `write`。行う前に確かめる。使うパーツ: `news-digest`

今の口: `POST /api/rss/digest`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `ダイジェストの素材になる記事がありません`: まとめる元になる記事がありません。先に、フィードを登録して更新してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

今日の分がもうあれば書き換える。答えは書き終えてから返る (1 分半まで)。AI が答えない時は、理由の無い 500 になる。

## 移る先

`#hub-news`
