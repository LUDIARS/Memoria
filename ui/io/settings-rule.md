# 帰宅と出発の知らせ 1 つ (`settings-rule`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-rule`

受け取る値 (`#settings-rule?名前=値`): `id`

必須パーツ:

- `setting-rule-edit`: 届く文や送り先を直します。

## 読む

### `setting-rules.get`

帰宅と出発の知らせ 1 つを、欄ごとに。段は `read`。使うパーツ: `setting-rule-edit`

**Memoria (C++) に、まだ口が無い。** 今の答えでは、送り先が並びになっている。「LINE へ送るか」を入力欄の初めの値にできない。 想定する口: `GET /api/home-presence/rules/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字 | 必須 | `{$props.id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `categories` | 文字 | 必ず |
| `channel` | 文字 | 必ず |
| `deadline` | `all` `due_today_or_overdue` | 必ず |
| `discord` | 真偽 | 必ず |
| `enabled` | 真偽 | 必ず |
| `event` | `approach` `arrive` `depart` | 必ず |
| `includeTasks` | 真偽 | 必ず |
| `line` | 真偽 | 必ず |
| `message` | 文字 | 必ず |
| `name` | 文字 | 必ず |
| `sendWhenEmpty` | 真偽 | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `not found`: 見つかりません。もう消されています。

categories は「, 」で区切った 1 つの文字。

### `setting-presence.get`

帰宅と出発の見張りと、知らせの決まり。段は `read`。使うパーツ: `setting-rule-edit`

今の口: `GET /api/home-presence`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `choices.channels` | 文字の並び | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `setting-rules.save`

帰宅と出発の知らせを直す。段は `write`。使うパーツ: `setting-rule-edit`

**Memoria (C++) に、まだ口が無い。** 今の口は、決まりの並びの全部を 1 度に置き換える。1 つだけ足す、直す、消す組み立ては、今の画面のコード (ui/settings/home_screens.cpp と presence_rules.cpp) にある。 想定する口: `PUT /api/home-presence/rules/{id}`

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
| `id` | 文字 | 必須 | `{$props.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `not found`: 見つかりません。もう消されています。

### `setting-rules.remove`

帰宅と出発の知らせを消す。段は `human`。行う前に確かめる。使うパーツ: `setting-rule-edit`

**Memoria (C++) に、まだ口が無い。** 今の口は、決まりの並びの全部を 1 度に置き換える。1 つだけ足す、直す、消す組み立ては、今の画面のコード (ui/settings/home_screens.cpp と presence_rules.cpp) にある。 想定する口: `DELETE /api/home-presence/rules/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字 | 必須 | `{$props.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `not found`: 見つかりません。もう消されています。

## 移る先

`#settings-home`
