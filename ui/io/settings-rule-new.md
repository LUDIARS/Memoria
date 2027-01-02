# 帰宅と出発の知らせを足す (`settings-rule-new`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-rule-new`

必須パーツ:

- `setting-rule-new`: 出かける時の買い物など、忘れたくない事を知らせます。

## 読む

### `setting-presence.get`

帰宅と出発の見張りと、知らせの決まり。段は `read`。使うパーツ: `setting-rule-new`

今の口: `GET /api/home-presence`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `choices.categories` | 文字の並び | 必ず |
| `choices.channels` | 文字の並び | 必ず |
| `choices.defaultMessages.approach` | 文字 | 必ず |
| `choices.defaultMessages.arrive` | 文字 | 必ず |
| `choices.defaultMessages.depart` | 文字 | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `setting-rules.add`

帰宅と出発の知らせを足す。段は `write`。使うパーツ: `setting-rule-new`

**Memoria (C++) に、まだ口が無い。** 今の口は、決まりの並びの全部を 1 度に置き換える。1 つだけ足す、直す、消す組み立ては、今の画面のコード (ui/settings/home_screens.cpp と presence_rules.cpp) にある。 想定する口: `POST /api/home-presence/rules`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、80 文字まで | 必須 | 入力欄「名前」 |
| `enabled` | 真偽 | 必須 | 入力欄「この知らせを使う」 |
| `event` | `approach` `arrive` `depart` | 必須 | 入力欄「きっかけ」 |
| `message` | 文字、200 文字まで | 任意 | 入力欄「一言」 |
| `includeTasks` | 真偽 | 必須 | 入力欄「条件に合うタスクを添える」 |
| `categories` | 文字 | 任意 | 入力欄「タスクの分類」 |
| `deadline` | `all` `due_today_or_overdue` | 必須 | 入力欄「タスクの期限」 |
| `sendWhenEmpty` | 真偽 | 必須 | 入力欄「当てはまるタスクが無くても送る」 |
| `line` | 真偽 | 必須 | 入力欄「LINE へ送る」 |
| `discord` | 真偽 | 必須 | 入力欄「Discord へ送る」 |
| `channel` | 文字 | 任意 | 入力欄「Discord のチャンネル」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

categories は「,」で区切った文字。空なら全部。Discord のチャンネルを決めなければ announce。

## 移る先

`#settings-home`
