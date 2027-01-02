# ノート (`notes`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

共有ワークスペースの記事を探して読みます。書くのは Tabula です。

開く所: `#notes`

受け取る値 (`#notes?名前=値`): `q`、`offset`

必須パーツ:

- `note-list`: 前に書いた記事を探すためです。

## 読む

### `notes.place`

ノートの置き場所 (Tabula) と、手元か共有か。段は `read`。使うパーツ: `note-list`

今の口: `GET /api/tabula`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `mode` | `local` `shared` | 必ず |
| `url` | 文字 | 必ず |

断り:

- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `local_tabula_only`: 手元のノートは、Memoria の画面からだけ開けます。
- `Invalid URL`: ノートの番地の設定が正しくありません。
- `Invalid Tabula endpoint`: ノートの番地の設定が正しくありません。
- `Invalid MEMORIA_TABULA_MODE`: ノートを手元と共有のどちらに置くかの設定が、正しくありません。
- `MEMORIA_TABULA_URL is required from the service catalog`: 手元のノートの番地が設定されていません。
- `TABULA_URL is required`: 共有のノートの番地が設定されていません。

mode が local の時、url は /tabula/ から始まる道。

### `notes.list`

共有ワークスペースの記事の一覧。段は `read`。使うパーツ: `note-list`

今の口: `GET /api/tabula/pages`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `q` | 文字、200 文字まで | 任意 | `{$state.q}` |
| `offset` | 整数 | 任意 | `{$props.offset\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].id` | 文字 | 必ず |
| `items[].ownerName` | 文字 (空あり) | 無い時がある |
| `items[].title` | 文字 | 必ず |
| `items[].updatedAt` | ISO 8601 の時刻 (空あり) | 無い時がある |
| `nextOffset` | 整数 (空あり) | 無い時がある |

1 件も無い時: 「共有の記事はありません。」

断り:

- `invalid offset`: 続きの場所が正しくありません。はじめから開き直してください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `local_tabula_only`: 手元のノートは、Memoria の画面からだけ開けます。
- `Invalid URL`: ノートの番地の設定が正しくありません。
- `Invalid Tabula endpoint`: ノートの番地の設定が正しくありません。
- `Invalid MEMORIA_TABULA_MODE`: ノートを手元と共有のどちらに置くかの設定が、正しくありません。
- `MEMORIA_TABULA_URL is required from the service catalog`: 手元のノートの番地が設定されていません。
- `TABULA_URL is required`: 共有のノートの番地が設定されていません。
- `Tabula read token is required`: ノートを読む鍵が設定されていません。

答えは Tabula の物をそのまま渡す。形は Node 版の画面 (server/public/src/tabula-feed.ts) の型から取った。Tabula が断った時の語は「Tabula の取得に失敗しました (番号)」で、番号が入るので言い換え表に書けない。

## 移る先

`#hub-database`、`#note`、`#notes`、`/ui/notes`
