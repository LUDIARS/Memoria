# 帰宅と出発、LINE (`settings-home`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-home`

必須パーツ:

- `setting-presence`: 家に着いた、出た、を見分けられるようにします。
- `setting-rule-list`: いつ、何が、どこへ届くかを確かめます。
- `setting-line`: 知らせが LINE に届くようにします。

## 読む

### `setting-presence.get`

帰宅と出発の見張りと、知らせの決まり。段は `read`。使うパーツ: `setting-presence`、`setting-rule-list`

今の口: `GET /api/home-presence`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `config.cooldownMin` | 整数 | 必ず |
| `config.enabled` | 真偽 | 必ず |
| `config.hysteresisM` | 整数 | 必ず |
| `config.nearRadiusM` | 整数 | 必ず |
| `config.staleMin` | 整数 | 必ず |
| `rules[].destinations[].channel` | 文字 | 無い時がある |
| `rules[].destinations[].kind` | `line` `discord` | 必ず |
| `rules[].enabled` | 真偽 | 必ず |
| `rules[].event` | `approach` `arrive` `depart` | 必ず |
| `rules[].filter.categories` | 文字の並び | 必ず |
| `rules[].filter.deadline` | `all` `due_today_or_overdue` | 必ず |
| `rules[].id` | 文字 | 必ず |
| `rules[].includeTasks` | 真偽 | 必ず |
| `rules[].message` | 文字 | 必ず |
| `rules[].name` | 文字 | 必ず |
| `rules[].sendWhenEmpty` | 真偽 | 必ず |
| `status.gpsAgeMin` | 数 (空あり) | 無い時がある |
| `status.home` | 組 (空あり) | 必ず |
| `status.home.name` | 文字 | 無い時がある |
| `status.home.radiusM` | 数 | 無い時がある |
| `status.zone` | `home` `near` `away` (空あり) | 無い時がある |

1 件も無い時: 「まだ知らせはありません。「知らせを足す」で作ります。」、「送り先がありません。」

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

### `setting-line.get`

LINE へ送る設定。段は `read`。使うパーツ: `setting-line`

今の口: `GET /api/line/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `to` | 文字 | 必ず |
| `token_set` | 真偽 | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

### `setting-relay.get`

LINE から話しかけるための中継の様子。段は `read`。使うパーツ: `setting-relay`

今の口: `GET /api/line/relay`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `linked_talks` | 整数 | 必ず |
| `token_set` | 真偽 | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `setting-presence.save`

帰宅と出発の見張りを保存する。段は `write`。使うパーツ: `setting-presence`

今の口: `PUT /api/home-presence`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | 入力欄「帰宅と出発を見張る」 |
| `nearRadiusM` | 整数 | 必須 | 入力欄「「近く」の半径 (m)」 |
| `hysteresisM` | 整数 | 必須 | 入力欄「境目の余裕 (m)」 |
| `staleMin` | 整数 | 必須 | 入力欄「これより古い位置では決めない (分)」 |
| `cooldownMin` | 整数 | 必須 | 入力欄「同じ知らせを次に出すまで (分)」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `config must be an object`: 送った中身を読めませんでした。画面を開き直してください。

画面の口は、平らな入力を受けて、今の口の形に組み直す。今の口は { config: { … } } を受ける。数は決まった範囲に丸める。

### `setting-rules.test`

知らせを 1 つ、試しに送る。段は `human`。行う前に確かめる。使うパーツ: `setting-rule-list`

今の口: `POST /api/home-presence/rules/{id}/test`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字 | 必須 | `{id}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `count` | 整数 | 無い時がある |
| `results[].kind` | `line` `discord` | 無い時がある |
| `results[].ok` | 真偽 | 無い時がある |
| `results[].reason` | 文字 (空あり) | 無い時がある |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `not_found`: 見つかりません。もう消されています。
- `送り先がありません`: 送り先がありません。LINE か Discord を選んでください。
- `どこにも届きませんでした`: どこにも届きませんでした。LINE と Discord の設定を確かめてください。

今の口は、断る時に error を返さず、reason か、送り先ごとの results に理由を入れる。画面の口は、reason を error に直し、どこにも届かない時は「どこにも届きませんでした」とする。

### `setting-line.save`

LINE の送り先を保存する。段は `write`。行う前に確かめる。使うパーツ: `setting-line`

今の口: `PUT /api/line/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `to` | 文字 | 必須 | 入力欄「送り先の ID」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `送り先 ID は U / C / R で始まる 33 文字の ID を入れてください`: 送り先は、U か C か R で始まる 33 文字の ID を入れてください。

鍵はここでは送らない。送らなければ、前の鍵が残る。

### `setting-line.test`

LINE へ、試しの文を送る。段は `human`。行う前に確かめる。使うパーツ: `setting-line`

今の口: `POST /api/line/test`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。
- `LINE のチャネルアクセストークンが未設定です`: LINE の鍵がありません。設定の「帰宅と出発、LINE」から入れてください。
- `LINE の送り先 ID が未設定です`: LINE の送り先がありません。設定の「帰宅と出発、LINE」で入れてください。
- `LINE につながりませんでした`: LINE につながりませんでした。少し待ってから、もう一度試してください。

LINE が断った時は「LINE が 400 を返しました」のように、番号と中身の入った文になる。

### `setting-line.clear-token`

LINE の鍵を消す。段は `human`。行う前に確かめる。使うパーツ: `setting-line`

今の口: `PUT /api/line/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `clearToken` | 真偽 | 必須 | `true` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

### `setting-relay.clear-token`

中継の鍵を消す。段は `human`。行う前に確かめる。使うパーツ: `setting-relay`

今の口: `DELETE /api/line/relay/token`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

## 移る先

`#settings-rule`、`#settings-rule-new`、`/ui/settings/home`
