# エラー (`log-errors`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

サーバが断った要求と、失敗した要求です。

開く所: `#log-errors`

必須パーツ:

- `log-errors`: 動かない時に、何が失敗したかを見つけるためです。

## 読む

### `log-errors.list`

サーバが断った要求と、失敗した要求。段は `read`。使うパーツ: `log-errors`

今の口: `GET /api/error-log`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].id` | 整数 | 必ず |
| `items[].method` | 文字 | 必ず |
| `items[].occurred_at` | ISO 8601 の時刻 | 必ず |
| `items[].path` | 文字 | 必ず |
| `items[].status` | 整数 | 必ず |

1 件も無い時: 「記録された失敗はありません。」

断り:

- `local_only`: Memoria を動かしている PC から開いた時だけ使えます。

新しい 200 件まで。Memoria を動かしている PC からだけ読める。

## 移る先

`#hub-worklog`
