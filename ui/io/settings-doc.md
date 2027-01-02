# 手引き 1 つ (`settings-doc`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-doc`

受け取る値 (`#settings-doc?名前=値`): `key`

必須パーツ:

- `setting-doc-view`: 手順を読みながら設定します。

## 読む

### `setting-docs.get`

手引き 1 つ。段は `read`。使うパーツ: `setting-doc-view`

今の口: `GET /api/setup-docs/{key}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `key` | 文字 | 必須 | `{$props.key}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `body` | 文字 | 必ず |
| `title` | 文字 | 必ず |

断り:

- `not found`: 見つかりません。もう消されています。

中身は Markdown。

## 移る先

`#settings-setup`
