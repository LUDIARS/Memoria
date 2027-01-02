# サイト (`domain`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

サイト 1 つの説明と、開いた回数です。

開く所: `#domain`

受け取る値 (`#domain?名前=値`): `domain`

必須パーツ:

- `domain-view`: どれだけ開いているかを見るためです。
- `domain-edit`: AI の説明が違う時に、直すためです。

## 読む

### `domains.list`

サイトごとの分類と、開いた回数。段は `read`。使うパーツ: `domain-view`

今の口: `GET /api/domains`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `q` | 文字 | 任意 | `{$props.domain}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].domain` | 文字 | 必ず |
| `items[].error` | 文字 (空あり) | 無い時がある |
| `items[].site_name` | 文字 (空あり) | 無い時がある |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].user_edited` | 整数 | 必ず |
| `items[].visits_today` | 整数 | 必ず |
| `items[].visits_total` | 整数 | 必ず |
| `items[].visits_week` | 整数 | 必ず |

1 件も無い時: 「開いた回数の一覧に、このサイトはありません。」

500 件まで。今日よく開いた順。

### `domains.show`

サイト 1 つの分類と説明。段は `read`。使うパーツ: `domain-edit`

今の口: `GET /api/domains/{domain}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `domain` | 文字 | 必須 | `{$props.domain}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `can_do` | 文字 (空あり) | 無い時がある |
| `description` | 文字 (空あり) | 無い時がある |
| `domain` | 文字 | 必ず |
| `domain_private` | 整数 | 必ず |
| `kind` | 文字 (空あり) | 無い時がある |
| `notes` | 文字 (空あり) | 無い時がある |
| `site_name` | 文字 (空あり) | 無い時がある |

断り:

- `not found`: 見つかりません。もう消されています。

## 行う

### `domains.edit`

サイトの分類と説明を直す。段は `write`。使うパーツ: `domain-edit`

今の口: `PATCH /api/domains/{domain}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `site_name` | 文字 (空あり) | 任意 | 入力欄「サイト名」 |
| `description` | 文字 (空あり) | 任意 | 入力欄「どんなサイトか」 |
| `can_do` | 文字 (空あり) | 任意 | 入力欄「できる事」 |
| `kind` | 文字 (空あり) | 任意 | 入力欄「種類」 |
| `notes` | 文字 (空あり) | 任意 | 入力欄「メモ」 |
| `domain` | 文字 | 必須 | `{$reads.site.domain}` |
| `domain_private` | 真偽 | 任意 | `true`、`false` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。

どの欄を直しても「自分で編集した」印が付き、その後の AI の分類は名前、概要、できること、種類を変えない。日記に出すかだけを変えた時も同じ。

### `domains.classify`

AI に分類し直させる。辞書に無ければ足す。段は `write`。使うパーツ: `domain-edit`

今の口: `POST /api/domains/{domain}/regenerate`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `domain` | 文字 | 必須 | `{$reads.site.domain}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `skipped domain`: Memoria を動かしている PC の番地は、分類できません。

### `domains.remove`

サイトを辞書から消す。段は `human`。行う前に確かめる。使うパーツ: `domain-edit`

今の口: `DELETE /api/domains/{domain}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `domain` | 文字 | 必須 | `{$reads.site.domain}` |

答えの中身は使わない。行えたかどうかだけを見る。

## 移る先

`#domains`
