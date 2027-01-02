# サイトの辞書 (`domains`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

よく見るサイトが何のサイトかを覚えておきます。

開く所: `#domains`

必須パーツ:

- `domain-list`: 見ているサイトが何の物かを確かめるためです。

## 読む

### `domains.list`

サイトごとの分類と、開いた回数。段は `read`。使うパーツ: `domain-list`

今の口: `GET /api/domains`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `q` | 文字 | 任意 | `{$state.q}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].description` | 文字 (空あり) | 無い時がある |
| `items[].domain` | 文字 | 必ず |
| `items[].domain_private` | 整数 | 必ず |
| `items[].kind` | 文字 (空あり) | 無い時がある |
| `items[].site_name` | 文字 (空あり) | 無い時がある |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].visits_today` | 整数 | 必ず |
| `items[].visits_week` | 整数 | 必ず |

1 件も無い時: 「当てはまるサイトはありません。開いた記録ができると、自動で足されます。」

500 件まで。今日よく開いた順。

## 行う

### `domains.add-url`

URL かホスト名を辞書に足し、AI に分類させる。段は `write`。使うパーツ: `domain-add`

今の口: `POST /api/domains/from-url`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `url` | 文字 | 必須 | 入力欄「URL かホスト名」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `domain` | 文字 | 必ず |
| `duplicate` | 真偽 | 必ず |

断り:

- `url required`: URL かホスト名を入れてください。
- `invalid url: Invalid URL`: URL かホスト名が正しくありません。
- `url or hostname required`: URL かホスト名を入れてください。
- `localhost / loopback はスキップされます`: Memoria を動かしている PC の番地は、サイトの辞書に入れられません。

### `domains.classify-visited`

開いた事があって辞書に無いサイトを、全部 AI に分類させる。段は `write`。行う前に確かめる。使うパーツ: `domain-add`

今の口: `POST /api/domains/recatalog-all`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `force` | 真偽 | 任意 | `false` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `queued` | 整数 | 必ず |
| `skipped_existing` | 整数 | 必ず |

## 移る先

`#domain`、`#hub-database`
