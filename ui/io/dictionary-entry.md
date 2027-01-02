# 単語 (`dictionary-entry`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

単語 1 つの説明を書き、つながる記録を開きます。

開く所: `#dictionary-entry`

受け取る値 (`#dictionary-entry?名前=値`): `id`

必須パーツ:

- `dict-edit`: 自分の言葉で、説明を書くためです。

## 読む

### `dict.show`

単語 1 つと、つながっている記録。段は `read`。使うパーツ: `dict-edit`

今の口: `GET /api/dictionary/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `definition` | 文字 (空あり) | 無い時がある |
| `id` | 整数 | 必ず |
| `notes` | 文字 (空あり) | 無い時がある |
| `term` | 文字 | 必ず |

断り:

- `not found`: 見つかりません。もう消されています。

時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `dict-links.list`

つながっている記録の名前と、元のページ。段は `read`。使うパーツ: `dict-links`

**Memoria (C++) に、まだ口が無い。** 今の口は種類と番号だけを返す。名前は C++ の画面 (ui/dictionary/entry_views.cpp) が 1 件ずつ読んで付けている。 想定する口: `GET /api/dictionary/{id}/links`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].label` | 文字 (空あり) | 無い時がある |
| `items[].source_id` | 整数 | 必ず |
| `items[].source_kind` | `cloud` `dig` `bookmark` | 必ず |
| `items[].url` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「つながっている記録はありません。」

断り:

- `not found`: 見つかりません。もう消されています。

もう無い記録は、label を空にする。url はブックマークの時だけ。

## 行う

### `dict.edit`

単語、説明、メモを直す。段は `write`。使うパーツ: `dict-edit`

今の口: `PATCH /api/dictionary/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `term` | 文字 | 必須 | 入力欄「単語」 |
| `definition` | 文字 (空あり) | 任意 | 入力欄「説明」 |
| `notes` | 文字 (空あり) | 任意 | 入力欄「メモ」 |
| `id` | 整数 | 必須 | `{$reads.entry.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `not found`: 見つかりません。もう消されています。
- `term required`: 単語を書いてください。
- `同じ用語がもうあります`: 同じ単語がもうあります。

### `dict.remove`

単語を辞書から消す。段は `human`。行う前に確かめる。使うパーツ: `dict-edit`

今の口: `DELETE /api/dictionary/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$reads.entry.id}` |

答えの中身は使わない。行えたかどうかだけを見る。

### `dict-links.remove`

記録とのつながりを外す。記録は残る。段は `write`。行う前に確かめる。使うパーツ: `dict-links`

今の口: `DELETE /api/dictionary/{id}/links`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `source_kind` | `cloud` `dig` `bookmark` | 必須 | `{source_kind}` |
| `source_id` | 整数 | 必須 | `{source_id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `source_kind required`: つながりの種類がありません。
- `source_id required`: つながりの相手がありません。

## 移る先

`#bookmark`、`#dictionary`、`/ui/dig?cloud={source_id}`、`/ui/dig?open={source_id}`
