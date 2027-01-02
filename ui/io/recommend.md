# おすすめ (`recommend`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

直近 1 週間の記録を、分野ごとの AI が調べて、いま役に立つ読み物を選びます。

開く所: `#recommend`

必須パーツ:

- `recommend-run`: 新しいおすすめを作らせ、いつの物かを確かめます。
- `recommend-list`: 選ばれた訳を見て、読むか、断るかを決めます。

## 読む

### `recommend.show`

最後の分析のおすすめと、参考にならないと断った物。段は `read`。使うパーツ: `recommend-list`、`recommend-refused`、`recommend-run`

今の口: `GET /api/recommendations`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `available` | 真偽 | 必ず |
| `items[].agent_kinds` | `browser_history` `bookmarks` `git_commits` `claude_prompts` `games_apps` `notes_digs` `news` `ai_articles`の並び | 必ず |
| `items[].axis` | `stagnation` `news_antenna` | 必ず |
| `items[].expected_value` | 文字 | 必ず |
| `items[].title` | 文字 | 必ず |
| `items[].url` | 文字 | 必ず |
| `items[].why` | 文字 | 必ず |
| `not_useful_items[].id` | 整数 | 必ず |
| `not_useful_items[].reason` | 文字 | 必ず |
| `not_useful_items[].title` | 文字 | 必ず |
| `not_useful_items[].url` | 文字 (空あり) | 必ず |
| `reason` | 文字 | 無い時がある |
| `run.finished_at` | 文字 (空あり) | 無い時がある |
| `run.result_count` | 整数 (空あり) | 無い時がある |
| `run.started_at` | 文字 | 無い時がある |
| `running` | 真偽 | 無い時がある |

1 件も無い時: 「いま出せるおすすめはありません。「おすすめを作る」を押して始めてください。」、「まだありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

AI が選ばれていない時は、断らずに available が偽で返る。items には、断った後の物も残る。ブックマークにあるかどうかの欄は無い。時刻は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

## 行う

### `recommend.run`

おすすめを AI に作らせる。段は `write`。行う前に確かめる。使うパーツ: `recommend-run`

今の口: `POST /api/recommendations/run`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `force` | 真偽 | 任意 | `false`、`true` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `already_running`: いま、おすすめを作っています。終わるまで待ってください。
- `recommendation_agent が AI に設定されていません`: おすすめを調べる AI が選ばれていません。設定の「AI の使い方」から「仕事ごとの AI とモデル」を開いて、選んでください。
- `recommendation_synthesize が AI に設定されていません`: おすすめをまとめる AI が選ばれていません。設定の「AI の使い方」から「仕事ごとの AI とモデル」を開いて、選んでください。
- `OpenAI API key が未設定です`: OpenAI の鍵がありません。設定の「外のサービス」から入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

裏で 5 分から 30 分動く。force が真なら、動いている分析をやめて始めからやり直す。

### `recommend.keep`

おすすめのページをブックマークに入れる。段は `write`。使うパーツ: `recommend-list`

今の口: `POST /api/visits/bookmark`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `urls` | 文字の並び | 必須 | `["{url}"]` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `results[].error` | 文字 | 無い時がある |
| `results[].status` | `queued` `duplicate` `skipped` `error` | 必ず |

断り:

- `urls[] required`: ページを選んでください。
- `urls must be 50 or fewer`: 一度に保存できるのは、50 件までです。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

1 件ずつの失敗は、断らずに results の中の status と error で返る。

### `recommend.refuse`

おすすめを「参考にならない」に入れる。段は `write`。使うパーツ: `recommend-list`

今の口: `POST /api/recommendations/not-useful`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `reason` | 文字、1000 文字まで | 必須 | 入力欄「同じ考え方の物を、次から出さないための判断の基準」 |
| `title` | 文字、300 文字まで | 必須 | `{title}` |
| `url` | 文字、2000 文字まで | 必須 | `{url}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `title, url, reason are required`: 判断の基準を書いてください。
- `input is too long`: 長すぎます。判断の基準は、1000 文字までにしてください。
- `url is invalid`: おすすめの URL が正しくないので、記録できません。
- `url must use http or https`: おすすめの URL が正しくないので、記録できません。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

外す口は無い。同じ URL でもう一度送ると、判断の基準が書き換わる。

## 移る先

`#hub-ai`、`#settings-models`
