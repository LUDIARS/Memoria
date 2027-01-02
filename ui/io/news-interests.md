# 興味のテーマ (`news-interests`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

AI が記事を採点する時の、あなたの好みです。

開く所: `#news-interests`

必須パーツ:

- `news-interest-add`: 見たい記事を言葉で伝えます。
- `news-interest-list`: いま何を好みとして採点しているかを確かめます。

## 読む

### `news-interests.list`

採点に使う興味のテーマ。段は `read`。使うパーツ: `news-interest-list`

今の口: `GET /api/rss/interests`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].enabled` | 整数 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].label` | 文字 | 必ず |
| `items[].prompt` | 文字 | 必ず |
| `items[].weight` | 数 | 必ず |

1 件も無い時: 「興味のテーマがまだありません。足すと、AI が記事をあなたの好みで採点します。」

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

### `news-interests.add`

興味のテーマを足す。段は `write`。使うパーツ: `news-interest-add`

今の口: `POST /api/rss/interests`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `label` | 文字、80 文字まで | 必須 | 入力欄「テーマの名前」 |
| `prompt` | 文字、1000 文字まで | 必須 | 入力欄「どんな記事を見たいか」 |
| `weight` | 数 | 任意 | 入力欄「重み」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `label and prompt required`: テーマの名前と、どんな記事を見たいかを書いてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

weight の幅 (0 から 2) は、今の画面の入力欄だけが見ていて、口は見ていない。

### `news-interests.switch`

興味のテーマを休ませる、また使う。段は `write`。使うパーツ: `news-interest-list`

今の口: `PATCH /api/rss/interests/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |
| `enabled` | 真偽 | 必須 | `false`、`true` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

無い番号でも、行えたと答える。

### `news-interests.remove`

興味のテーマを消す。段は `human`。行う前に確かめる。使うパーツ: `news-interest-list`

今の口: `DELETE /api/rss/interests/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not found`: 見つかりません。もう消されています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `news.rescore`

全部の記事を、裏で採点し直す。段は `write`。行う前に確かめる。使うパーツ: `news-interest-list`

今の口: `POST /api/rss/rescore`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

1 回で採点するのは 200 件まで。残りは、次の取得の時に採点される。前に採点に失敗した記事 (ai_status が error) は入らない。古い点は、採点し直すまで残る。

## 移る先

`#hub-news`
